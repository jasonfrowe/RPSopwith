/*
 * The controls. The game takes 10 steps a second, but the keys are read every frame: a tap between two steps counts for the next.
 */
#include <rp6502.h>
#include "game.h"
#include "input.h"
#include "usb_hid_keys.h"
#include "xram.h"

static uint8_t keys[32];
static gamepad_player_t pad;
static uint8_t now, last, fly, taps;
static uint8_t stale = 0xFF; /* held since before the flying began: A starts a game, and drops bombs */
bool arcade, pad_on;

#define DPAD_CONNECTED 0x80
#define BTN0_A 0x01
#define BTN0_B 0x02
#define BTN0_X 0x08
#define BTN0_Y 0x10
#define BTN0_L1 0x40
#define BTN0_R1 0x80
#define BTN1_L2 0x01
#define BTN1_R2 0x02
#define BTN1_SELECT 0x04
#define BTN1_START 0x08
#define STICK 56 /* of 127 */

static bool key(uint8_t code)
{
    return KEYBOARD_PRESSED(keys, code);
}

void input_init(void)
{
    xram0_set(XRAM_KEYBOARD, 0, sizeof(keyboard_t) + sizeof(gamepad_t));
    xreg_ria_keyboard(XRAM_KEYBOARD);
    xreg_ria_gamepad(XRAM_GAMEPAD);
}

void input_update(void)
{
    xram0_read(keys, XRAM_KEYBOARD, sizeof(keys));
    xram0_read(&pad, XRAM_GAMEPAD, sizeof(pad));
    uint8_t way = 0, b0 = 0, b1 = 0;
    pad_on = pad.dpad & DPAD_CONNECTED;
    if (pad_on) {
        way = pad.dpad & 15;    /* up, down, left, right: as ours */
        way |= (pad.ly < -STICK ? IN_UP : 0) | (pad.ly > STICK ? IN_DOWN : 0) | (pad.lx < -STICK ? IN_LEFT : 0) | (pad.lx > STICK ? IN_RIGHT : 0);
        b0 = pad.btn0;
        b1 = pad.btn1;
    }
    way |= (key(KEY_UP) ? IN_UP : 0) | (key(KEY_DOWN) ? IN_DOWN : 0) | (key(KEY_LEFT) ? IN_LEFT : 0) | (key(KEY_RIGHT) ? IN_RIGHT : 0);

    last = now;
    now = way;
    if (key(KEY_SPACE) || key(KEY_ENTER) || (b0 & BTN0_A))
        now |= IN_GO;
    if (key(KEY_ESC) || key(KEY_BACKSPACE) || (b0 & BTN0_B))
        now |= IN_BACK;
    if (key(KEY_P) || key(KEY_ENTER) || key(KEY_ESC) || (b1 & BTN1_START))
        now |= IN_START;
    if (key(KEY_G))
        now |= IN_LOOK;

    uint8_t was = fly;
    fly = 0;
    if ((way & (arcade ? IN_UP : IN_DOWN)) || key(KEY_COMMA))
        fly |= K_PULL;
    if ((way & (arcade ? IN_DOWN : IN_UP)) || key(KEY_SLASH))
        fly |= K_PUSH;
    if ((way & IN_RIGHT) || key(KEY_X))
        fly |= K_FASTER;
    if ((way & IN_LEFT) || key(KEY_Z))
        fly |= K_SLOWER;
    if (key(KEY_DOT) || (b0 & BTN0_Y))
        fly |= K_FLIP;
    if (key(KEY_SPACE) || (b0 & (BTN0_X | BTN0_R1)) || (b1 & BTN1_R2))
        fly |= K_FIRE;
    if (key(KEY_B) || (b0 & (BTN0_A | BTN0_L1)) || (b1 & BTN1_L2))
        fly |= K_BOMB;
    if (key(KEY_H) || (b0 & BTN0_B) || (b1 & BTN1_SELECT))
        fly |= K_HOME;
    stale &= fly;
    fly &= ~stale;
    taps |= fly & ~was;
}

bool pressed(uint8_t what)
{
    return now & ~last & what;
}

uint8_t input_fly(void)
{
    uint8_t k = (fly & (uint8_t)~(K_FLIP | K_HOME)) | taps;
    taps = 0;
    return k;
}

void input_forget(void)
{
    taps = 0;
    stale = 0xFF;
    last = now = 0xFF;
}
