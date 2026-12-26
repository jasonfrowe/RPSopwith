/* The instruments: the score, the lives, the map and four gauges. Only what's changed is drawn, a thing or two a frame. */
#include <rp6502.h>
#include "game.h"
#include "xram.h"

#define SCALE 19            /* lines of the world to one of the map's */

static int32_t shown_score;
static uint8_t shown_bar[4], shown_level, turn, map_at;
static uint8_t dots_was[TARGETS + OXEN];

static uint8_t map_x(int16_t x)
{
    return (uint8_t)((uint16_t)x / SCALE);
}

static void dot(uint8_t n, bool on, int16_t x, int16_t y, uint8_t pic, uint8_t pal)
{
    mode5_csprite_t s = {MAP_X + map_x(x) - 1, on ? PLAY_H + MAP_Y + MAP_H - 4 - ((uint8_t)(y > 199 ? 199 : y < 0 ? 0 : y) >> 3) : 300,
                         ART(thing) + pic_at[PIC_DOT] + pic * 8, PAL(pal), MODE5_SIZE(4, 4), MODE5_4BPP};
    xram0_write(XRAM_MAP_SPR + n * sizeof(s), &s, sizeof(s));
}

/* Two lines of the map's ground */
static void map_piece(void)
{
    uint8_t tall[2];
    uint16_t x = (uint16_t)map_at * SCALE;
    for (uint8_t k = 0; k < 2; k++) {
        uint8_t most = 0;
        for (uint8_t n = SCALE; n; n--, x++)
            if (x < WORLD && ground[x] > most)
                most = ground[x];
        tall[k] = most >> 3;
    }
    RIA.addr0 = ART(hud) + (uint16_t)(MAP_Y + 1) * (HUD_W / 2) + (MAP_X + map_at) / 2;
    RIA.step0 = 127;            /* (a step is a signed byte, and a line is 160) */
    uint8_t step = HUD_W / 2 - 127;
    for (uint8_t y = MAP_H - 2; y; y--) {
        uint8_t v;
        if (old)
            v = (y == tall[0] ? 0x80 : 0x60) | (y == tall[1] ? 0x08 : 0x06);
        else
            v = (y <= tall[0] ? 0x80 : 0x60) | (y <= tall[1] ? 0x08 : 0x06);
        RIA.rw0 = v;
        RIA.addr0 += step;
    }
    RIA.step0 = 1;
}

static void hud_text(uint8_t row, uint8_t colour, const char *s)
{
    RIA.addr0 = XRAM_HUD_TXT + (uint16_t)row * (HUD_COLS * 2);
    RIA.step0 = 1;
    while (*s) {
        RIA.rw0 = (uint8_t)*s++;
        RIA.rw0 = colour;
    }
}

/* n: 0 to 28, in pairs of the gauge's lines */
static void bar(uint8_t k, uint8_t n)
{
    if (shown_bar[k] == n)
        return;
    shown_bar[k] = n;
    uint8_t colour = (uint8_t)(9 + k) * 0x11;
    uint16_t at = ART(hud) + (uint16_t)(3 + 7 * k) * (HUD_W / 2) + GAUGE_X / 2;
    for (uint8_t y = 0; y < 5; y++, at += HUD_W / 2) {
        RIA.addr0 = at;
        RIA.step0 = 1;
        for (uint8_t x = 0; x < GAUGE_W / 2; x++) {
            uint8_t v = x < n ? colour : 0xDD;
            if (k >= 2 && x < n) {      /* bombs and the throttle are counted */
                uint8_t each = k == 2 ? 5 : 7, m = x;
                while (m >= each)
                    m -= each;
                if (m == each - 1)
                    v = 0xDD;
            }
            RIA.rw0 = v;
        }
    }
}

void hud_reset(void)
{
    shown_score = -1;
    shown_level = 255;
    map_at = 0;
    for (uint8_t k = 0; k < 4; k++)
        shown_bar[k] = 255;
    for (uint8_t k = 0; k < TARGETS + OXEN; k++)
        dots_was[k] = 255;
}

void hud_update(void)
{
    static uint8_t blink;
    blink++;
    turn = turn == 4 ? 0 : turn + 1;
    if (map_at < MAP_W - 2) {
        map_piece();
        map_at += 2;
    }
    switch (turn) {
    case 0:
        bar(0, (uint8_t)((uint16_t)(p_fuel[0] < 0 ? 0 : p_fuel[0]) / 321));
        break;
    case 1:
        bar(1, (uint8_t)((p_rounds + 6) / 7 > 28 ? 28 : (p_rounds + 6) / 7));
        break;
    case 2:
        bar(2, p_bombs * 5);
        break;
    case 3:
        bar(3, p_accel[0] * 7);
        break;
    case 4:
        if (score != shown_score || level != shown_level) {
            shown_score = score;
            shown_level = level;
            hud_text(0, C_WHITE, number(score));
        }
        for (uint8_t k = 0; k < 5; k++) { /* the lives left */
            mode5_csprite_t s = {7 + k * 13, PLAY_H + 18, ART(thing) + pic_at[PIC_LIFE] + (k + crashes >= 5 ? 48 : 0), PAL(old ? PAL_OURS : PAL_FX), MODE5_SIZE(12, 8), MODE5_4BPP};
            xram0_write(XRAM_MAP_SPR + (TARGETS + OXEN + PLANES + k) * sizeof(s), &s, sizeof(s));
        }
    }
    /* The map: what stands, a few a frame, and the planes */
    static uint8_t next;
    for (uint8_t n = 3; n; n--) {
        next = next == TARGETS + OXEN - 1 ? 0 : next + 1;
        uint8_t i = O_TARGET + next, state = o_type[i] ? o_state[i] : FINISHED;
        if (dots_was[next] != state) {
            dots_was[next] = state;
            bool ox = i >= O_OX;
            dot(next, state == STANDING && !ox, o_x[i] + 8, ground[o_x[i] + 8] + 12, o_side[i] == 1 ? 3 : 2, PAL_FX);
        }
    }
    uint8_t i = blink & 3;
    dot(TARGETS + OXEN + i, o_state[i] != FINISHED && (i || (blink & 16)), o_x[i] + 8, o_y[i], i != 0, PAL_FX);
}
