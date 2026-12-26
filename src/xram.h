/* RP6502 XRAM Mapping */

#ifndef XRAM_H
#define XRAM_H

#include <rp6502.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "gen/assets.h"
#include "gen/sfx_ids.h"

/* Snippets from the docs, copied unchanged. */
/* https://picocomputer.github.io/sdk.html#xram-memory-map */

/* RIA Keyboard */

#define KEYBOARD_NO_KEY 0
#define KEYBOARD_NUM_LOCK 1
#define KEYBOARD_CAPS_LOCK 2
#define KEYBOARD_SCROLL_LOCK 3

#define KEYBOARD_PRESSED(keys, code) ((keys)[(code) >> 3] & (1 << ((code) & 7)))

#define xreg_ria_keyboard(...) xreg(0, 0, 0, __VA_ARGS__)

typedef struct
{
    uint8_t keys[32];
} keyboard_t; /* layout */

/* RIA Gamepads */

#define GAMEPAD_PLAYERS 4

#define xreg_ria_gamepad(...) xreg(0, 0, 2, __VA_ARGS__)

typedef struct
{
    uint8_t dpad;
    uint8_t sticks;
    uint8_t btn0;
    uint8_t btn1;
    int8_t lx;
    int8_t ly;
    int8_t rx;
    int8_t ry;
    uint8_t l2;
    uint8_t r2;
} gamepad_player_t;

typedef struct
{
    gamepad_player_t player[GAMEPAD_PLAYERS];
} gamepad_t; /* layout */

/* RIA OPL2 */

#define xreg_ria_opl(...) xreg(0, 1, 1, __VA_ARGS__)

typedef struct
{
    uint8_t reg[256];
} opl_t; /* layout */

/* RIA PSG */

#define PSG_CHANNELS 8

#define PSG_WAVE_SINE 0x00
#define PSG_WAVE_SQUARE 0x10
#define PSG_WAVE_SAWTOOTH 0x20
#define PSG_WAVE_TRIANGLE 0x30
#define PSG_WAVE_NOISE 0x40

#define PSG_GATE 0x01

#define PSG_FREQ_HZ(hz) ((hz) * 3u)
#define PSG_PAN(pan) ((uint8_t)((pan) * 2))

#define xreg_ria_psg(...) xreg(0x0, 0x1, 0x00, __VA_ARGS__)

typedef struct
{
    uint16_t freq;
    uint8_t duty;
    uint8_t attack;
    uint8_t decay;
    uint8_t release_wave;
    uint8_t pan_gate;
    uint8_t reserved;
} psg_channel_t;

typedef struct
{
    psg_channel_t channel[PSG_CHANNELS];
} psg_t; /* layout */

/* VGA Canvas */

#define xreg_vga_canvas(...) xreg(1, 0, 0, __VA_ARGS__)

#define CANVAS_CONSOLE 0
#define CANVAS_320X240 1
#define CANVAS_320X180 2
#define CANVAS_640X480 3
#define CANVAS_640X360 4

/* VGA Mode 1: Character */

#define xreg_vga_mode1(...) xreg(1, 0, 1, 1, __VA_ARGS__)

#define MODE1_1BPP 0x00
#define MODE1_4BPPR 0x01
#define MODE1_4BPP 0x02
#define MODE1_8BPP 0x03
#define MODE1_16BPP 0x04

#define MODE1_8X8 0x00
#define MODE1_8X16 0x08

typedef struct
{
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_chars;
    int16_t height_chars;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
    uint16_t xram_font_ptr;
} mode1_config_t; /* layout */

typedef struct
{
    uint8_t glyph_code;
    uint8_t bg_fg_index;
} mode1_4bpp_data_t; /* layout */

/* VGA Mode 2: Tile */

#define xreg_vga_mode2(...) xreg(1, 0, 1, 2, __VA_ARGS__)

#define MODE2_1BPP 0x00
#define MODE2_2BPP 0x01
#define MODE2_4BPP 0x02
#define MODE2_8BPP 0x03

#define MODE2_8X8 0x00
#define MODE2_16X16 0x08

typedef struct
{
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_tiles;
    int16_t height_tiles;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
    uint16_t xram_tile_ptr;
} mode2_config_t; /* layout */

/* VGA Mode 5: Sprite */

#define xreg_vga_mode5(...) xreg(0x1, 0x0, 0x01, 5, __VA_ARGS__)

#define MODE5_2BPP 0x01
#define MODE5_4BPP 0x02
#define MODE5_CUSTOM 0x38
#define MODE5_SIZE(w, h) (uint8_t)(((((h) / 4) - 1) << 4) | (((w) / 4) - 1))

typedef struct
{
    int16_t x_pos_px;
    int16_t y_pos_px;
    uint16_t xram_sprite_ptr;
    uint16_t palette_ptr;
    uint8_t width_height;
    uint8_t attributes;
} mode5_csprite_t; /* layout */

/* VGA Mode 3: Bitmap */

#define xreg_vga_mode3(...) xreg(1, 0, 1, 3, __VA_ARGS__)

#define MODE3_1BPP 0x00
#define MODE3_2BPP 0x01
#define MODE3_4BPP 0x02

typedef struct
{
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_px;
    int16_t height_px;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
} mode3_config_t; /* layout */

/* ------------------------------------------------------------------ */
/* Sopwith's XRAM.                                                    */
/* ------------------------------------------------------------------ */

#define PLAY_ROWS 26        /* of 8 lines: the sky and the ground. The instruments have the last 32 lines */
#define PLAY_H (PLAY_ROWS * 8)
#define SPRITES 96          /* of one picture */
#define MAP_SPR (TARGETS + OXEN + PLANES + 5) /* on the map, and the 5 lives */
#define LOGO_SPR (LOGO_W / 64)
#define TXT_COLS 40
#define HUD_COLS 8          /* the score's panel, 2 rows */
#define GROUND_COLS 48      /* the ground on the screen and a little more: a ring */
#define COL_TILES 5         /* tiles that a column of the ground has of its own */
#define PCM_BUFFER 768
#define SONG_BUFFER 512

typedef struct
{
    uint16_t c[16];
} palette_t;

/* As tools/gen_art.py writes them: one light of the day, */
typedef struct
{
    palette_t sky[BANDS], ground;
} light_t;

/* and one look, NEW or OLD */
typedef struct
{
    palette_t pal[PAL_COUNT];
    uint8_t plane[PLANE_FRAMES][PLANE_BYTES];
    uint8_t font[8][256];
    palette_t font_pal[8];  /* for each line of a letter */
    uint8_t thing[THING_BYTES];
    uint8_t hud[HUD_H][HUD_W / 2];
    uint8_t logo[LOGO_W * LOGO_H / 2];
    uint8_t sky_map[BANDS][SKY_COLS];
    uint8_t sky_tile[SKY_TILES][32];
    uint8_t ground_tile[STATIC_TILES][32];
} art_t;

typedef struct
{
    /* First, so the OPL2 registers start on a page boundary; and the PSG's 64 bytes must stay in one page. */
    opl_t opl;
    psg_t psg;
    keyboard_t keyboard;
    gamepad_t gamepad;
    mode2_config_t sky[BANDS]; /* plane 0: one for each row of tiles, as each has a palette and a place */
    mode2_config_t ground;     /* plane 1 */
    mode3_config_t hud;
    mode1_config_t txt_config[8], hud_txt_config; /* plane 2. One for each line of a letter */
    mode5_csprite_t spr[2][SPRITES];           /* plane 1. They take turns */
    mode5_csprite_t map_spr[MAP_SPR];
    mode5_csprite_t logo_spr[LOGO_SPR];        /* plane 2 */
    light_t light;
    mode1_4bpp_data_t txt[PLAY_ROWS][TXT_COLS];
    mode1_4bpp_data_t hud_txt[2][HUD_COLS];
    uint8_t song[SONG_BUFFER];
    uint8_t pcm[PCM_BUFFER];
    uint8_t sfx_data[(SFX_BLOB_SIZE + 1) & ~1];
    uint8_t ground_map[PLAY_ROWS][GROUND_COLS];
    art_t art;                                     /* its last is the ground's tiles, */
    uint8_t col_tile[GROUND_COLS][COL_TILES][32];  /* which go on here */
} xram_layout_t;

#define XRAM_OPL offsetof(xram_layout_t, opl)
#define XRAM_PSG offsetof(xram_layout_t, psg)
#define XRAM_KEYBOARD offsetof(xram_layout_t, keyboard)
#define XRAM_GAMEPAD offsetof(xram_layout_t, gamepad)
#define XRAM_SKY offsetof(xram_layout_t, sky)
#define XRAM_GROUND offsetof(xram_layout_t, ground)
#define XRAM_HUD offsetof(xram_layout_t, hud)
#define XRAM_TXT_CONFIG offsetof(xram_layout_t, txt_config)
#define XRAM_HUD_TXT_CONFIG offsetof(xram_layout_t, hud_txt_config)
#define XRAM_SPR offsetof(xram_layout_t, spr)
#define XRAM_MAP_SPR offsetof(xram_layout_t, map_spr)
#define XRAM_LOGO_SPR offsetof(xram_layout_t, logo_spr)
#define XRAM_LIGHT offsetof(xram_layout_t, light)
#define XRAM_TXT offsetof(xram_layout_t, txt)
#define XRAM_HUD_TXT offsetof(xram_layout_t, hud_txt)
#define XRAM_SONG offsetof(xram_layout_t, song)
#define XRAM_PCM offsetof(xram_layout_t, pcm)
#define XRAM_SFX_DATA offsetof(xram_layout_t, sfx_data)
#define XRAM_GROUND_MAP offsetof(xram_layout_t, ground_map)
#define XRAM_ART offsetof(xram_layout_t, art)
#define XRAM_COL_TILE offsetof(xram_layout_t, col_tile)
#define ART(field) (XRAM_ART + offsetof(art_t, field))
#define PAL(n) (ART(pal) + (n) * sizeof(palette_t))

_Static_assert((XRAM_OPL & 0xFF) == 0, "The OPL2 registers must start on a page boundary.");
_Static_assert((XRAM_PSG >> 8) == ((XRAM_PSG + sizeof(psg_t) - 1) >> 8), "The PSG must be in one page.");
_Static_assert(!(XRAM_ART & 1) && !(XRAM_LIGHT & 1), "A palette at an odd address isn't used, and nothing says so.");
_Static_assert(XRAM_COL_TILE == ART(ground_tile) + STATIC_TILES * 32, "The ground's tiles must be in one piece.");
_Static_assert(STATIC_TILES + GROUND_COLS * COL_TILES <= 256, "Too many tiles for a byte.");
_Static_assert(sizeof(xram_layout_t) <= 0xFF00u, "Too much XRAM.");

#endif
