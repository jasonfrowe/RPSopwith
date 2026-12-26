/*
 * The screen. Plane 0 has the sky: a mode 2 for each row of tiles, as each has its own palette, and the clouds go by slower than the
 * hills. Plane 1 has the ground, whose tiles are made here as it comes into view, the instruments, and all the sprites, in two lists that
 * take turns. Plane 2 has the text and the title.
 */
#include <fcntl.h>
#include <rp6502.h>
#include <string.h>
#include <unistd.h>
#include "game.h"
#include "xram.h"

#ifndef SEEK_SET
#define SEEK_SET 0
#endif

#define MID 152             /* our plane's place on the screen */
#define TOP (PLAY_H - 1)    /* the line of height 0 */

bool old;
int16_t cam;
uint16_t late;

static uint8_t list, count; /* the sprites being drawn */
static uint8_t shown_list, shown_count;
static int16_t shown_cam;
static uint8_t blink;

/* ---------------------------------------------------------------- the ground */

static int16_t have_l, have_r;          /* the columns there are, of 8 lines of the world: from have_l to before have_r */
static uint8_t dug[24], dug_n;          /* columns to do again: of the ring */
static int16_t ring[GROUND_COLS];       /* the world's column in each */
static uint8_t earth[8][32];            /* the tiles of earth, to go on with under the grass */

static void ground_column(int16_t col)
{
    static uint8_t tile[COL_TILES * 32];
    static uint8_t rows[PLAY_ROWS];
    uint8_t slot = (uint8_t)((uint16_t)col % GROUND_COLS);
    ring[slot] = col;
    uint8_t top[10], high = 255, low = 0; /* one more on each side */
    const uint8_t *g = &ground[(uint16_t)col * 8];
    for (uint8_t k = 0; k < 10; k++) {
        uint8_t h = k == 0 ? (col ? g[-1] : g[0]) : k == 9 && col == WORLD / 8 - 1 ? g[7] : g[k - 1];
        top[k] = (uint8_t)(TOP - h);
        if (k && k < 9) {
            if (top[k] < high)
                high = top[k];
            if (top[k] > low)
                low = top[k];
        }
    }
    uint8_t first = high >> 3, last = (uint8_t)(low + 4) >> 3;
    if (last >= PLAY_ROWS)
        last = PLAY_ROWS - 1;
    if (last - first >= COL_TILES)
        last = first + COL_TILES - 1;
    uint8_t n = (uint8_t)(last - first + 1), base = first * 8, lines = n * 8;
    memset(tile, 0, sizeof(tile));
    for (uint8_t k = 0; k < 8; k++) {
        uint8_t t = top[k + 1], *to = &tile[(uint8_t)(t - base) * 4 + (k >> 1)];
        bool right = k & 1;
        if (old) {                      /* a line, as long as it takes to reach its neighbours */
            uint8_t end = t;
            if (top[k] > end)
                end = top[k];
            if (top[k + 2] > end)
                end = top[k + 2];
            for (uint8_t y = t; y <= end && (uint8_t)(y - base) < lines; y++, to += 4)
                *to |= right ? 0x01 : 0x10;
            continue;
        }
        const uint8_t *e = &earth[(col & 3)][k >> 1];
        uint8_t mask = right ? 0x0F : 0xF0;
        for (uint8_t y = t - base, d = 0; y < lines; y++, to += 4) {
            uint8_t v;
            if (d < 4) {
                static const uint8_t grass[4] = {0x11, 0x22, 0x22, 0x33};
                v = grass[d++];
            } else {
                uint8_t row = (uint8_t)(y + base);
                v = e[(row & 7) * 4 + ((row & 8) ? 128 : 0)];
            }
            *to |= v & mask;
        }
    }
    for (uint8_t r = 0; r < PLAY_ROWS; r++)
        rows[r] = r < first ? 0 : r <= last ? STATIC_TILES + slot * COL_TILES + (r - first) : old ? 0 : r >= 24 ? 9 + (col & 3) : 1 + (r & 1) * 4 + (col & 3);
    xram0_write(XRAM_COL_TILE + (uint16_t)slot * (COL_TILES * 32), tile, n * 32);
    RIA.addr0 = XRAM_GROUND_MAP + slot;
    RIA.step0 = GROUND_COLS;
    for (uint8_t r = 0; r < PLAY_ROWS; r++)
        RIA.rw0 = rows[r];
    RIA.step0 = 1;
}

/* So that there's ground from one line of the world for the screen's width, and a column on. At most n columns now */
static void ground_from(int16_t x, uint8_t n)
{
    int16_t l = x >> 3, r = l + 42;
    if (l)
        l--;
    if (r > WORLD / 8)
        r = WORLD / 8;
    if (have_l > r || have_r < l)
        have_l = have_r = l;
    while (n && have_r < r) {
        ground_column(have_r++);
        n--;
    }
    while (n && have_l > l) {
        ground_column(--have_l);
        n--;
    }
    if (have_r - have_l > GROUND_COLS) { /* the ring's come round */
        if (have_r > r)
            have_r = have_l + GROUND_COLS;
        else
            have_l = have_r - GROUND_COLS;
    }
}

void gfx_dug(int16_t x, uint8_t n)
{
    int16_t l = (x - 1) >> 3, r = (x + n) >> 3;
    for (; l <= r; l++)
        if (l >= have_l && l < have_r && dug_n < sizeof(dug)) {
            uint8_t slot = (uint8_t)((uint16_t)l % GROUND_COLS), k = 0;
            while (k < dug_n && dug[k] != slot)
                k++;
            if (k == dug_n)
                dug[dug_n++] = slot;
        }
}

void gfx_reset(void)
{
    have_l = have_r = 0;
    dug_n = 0;
    gfx_clear_fx();
    cam = o_x[0] - MID;
    if (cam < 0)
        cam = 0;
    if (cam > WORLD - 320)
        cam = WORLD - 320;
    ground_from(cam, 255);
}

/* ---------------------------------------------------------------- set up */

static void put(uint16_t at, const void *from, uint8_t n)
{
    xram0_write(at, from, n);
}

void gfx_init(void)
{
    xreg_vga_canvas(CANVAS_320X240); /* turns every plane off */
    xram0_set(XRAM_SPR, 0, sizeof(mode5_csprite_t[2][SPRITES]));
    xram0_set(XRAM_MAP_SPR, 0, sizeof(mode5_csprite_t[MAP_SPR + LOGO_SPR]));
    xram0_set(XRAM_TXT, 0, sizeof(mode1_4bpp_data_t[PLAY_ROWS][TXT_COLS]) + sizeof(mode1_4bpp_data_t[2][HUD_COLS]));
    for (uint8_t r = 0; r < BANDS; r++) {
        mode2_config_t c = {true, false, 0, 0, SKY_COLS, BANDS, ART(sky_map), XRAM_LIGHT + r * sizeof(palette_t), ART(sky_tile)};
        put(XRAM_SKY + r * sizeof(c), &c, sizeof(c));
        xreg_vga_mode2(MODE2_4BPP, XRAM_SKY + r * sizeof(c), 0, r * 8, r * 8 + 8);
    }
    mode2_config_t g = {true, false, 0, 0, GROUND_COLS, PLAY_ROWS, XRAM_GROUND_MAP, XRAM_LIGHT + offsetof(light_t, ground), ART(ground_tile)};
    put(XRAM_GROUND, &g, sizeof(g));
    xreg_vga_mode2(MODE2_4BPP, XRAM_GROUND, 1, 0, PLAY_H);
    mode3_config_t h = {false, false, 0, PLAY_H, HUD_W, HUD_H, ART(hud), PAL(PAL_HUD)};
    put(XRAM_HUD, &h, sizeof(h));
    xreg_vga_mode3(MODE3_4BPP, XRAM_HUD, 1, PLAY_H, 240);
    xreg_vga_mode5(MODE5_CUSTOM, XRAM_MAP_SPR, MAP_SPR, 1, PLAY_H, 240);
    for (uint8_t l = 0; l < 8; l++) {
        mode1_config_t t = {false, false, 0, 0, TXT_COLS, PLAY_ROWS, XRAM_TXT, ART(font_pal) + l * sizeof(palette_t), ART(font)};
        put(XRAM_TXT_CONFIG + l * sizeof(t), &t, sizeof(t));
    }
    for (uint8_t y = 0; y < PLAY_H; y++)
        xreg_vga_mode1(MODE1_4BPP | MODE1_8X8, XRAM_TXT_CONFIG + (y & 7) * sizeof(mode1_config_t), 2, y, y + 1);
    mode1_config_t u = {false, false, 6, PLAY_H + 6, HUD_COLS, 2, XRAM_HUD_TXT, ART(font_pal), ART(font)};
    put(XRAM_HUD_TXT_CONFIG, &u, sizeof(u));
    xreg_vga_mode1(MODE1_4BPP | MODE1_8X8, XRAM_HUD_TXT_CONFIG, 2, PLAY_H, 240);
    gfx_logo(false);
    xreg_vga_mode5(MODE5_CUSTOM, XRAM_LOGO_SPR, LOGO_SPR, 2, 0, 100);
}

void gfx_light(void)
{
    int fd = open("ROM:light.bin", O_RDONLY);
    lseek(fd, (long)(old ? LIGHTS : level % LIGHTS) * (long)sizeof(light_t), SEEK_SET);
    read_xram(XRAM_LIGHT, sizeof(light_t), fd);
    close(fd);
}

void gfx_look(void)
{
    int fd = open(old ? "ROM:old.bin" : "ROM:new.bin", O_RDONLY);
    uint16_t at = XRAM_ART, left = sizeof(art_t);
    while (left) {
        int got = read_xram(at, left > 0x4000 ? 0x4000 : left, fd);
        if (got <= 0)
            break;
        at += (uint16_t)got;
        left -= (uint16_t)got;
    }
    close(fd);
    xram0_read(earth, ART(ground_tile) + 32, sizeof(earth));
    gfx_light();
    have_l = have_r = 0;
    ground_from(cam, 255);
}

void gfx_logo(bool on)
{
    for (uint8_t k = 0; k < LOGO_SPR; k++) {
        mode5_csprite_t s = {32 + k * 64, on ? 22 : 300, ART(logo) + k * (LOGO_H * 32), PAL(PAL_LOGO), MODE5_SIZE(64, LOGO_H), MODE5_4BPP};
        put(XRAM_LOGO_SPR + k * sizeof(s), &s, sizeof(s));
    }
}

/* ---------------------------------------------------------------- text */

void text(uint8_t col, uint8_t row, uint8_t colour, const char *s)
{
    RIA.addr0 = XRAM_TXT + ((uint16_t)row * TXT_COLS + col) * 2;
    RIA.step0 = 1;
    while (*s) {
        RIA.rw0 = (uint8_t)*s++;
        RIA.rw0 = colour;
    }
}

void text_centre(uint8_t row, uint8_t colour, const char *s)
{
    text((uint8_t)(TXT_COLS - strlen(s)) / 2, row, colour, s);
}

void text_clear(uint8_t row, uint8_t rows)
{
    xram0_set(XRAM_TXT + (uint16_t)row * (TXT_COLS * 2), 0, (uint16_t)rows * (TXT_COLS * 2));
}

/* w cells alike */
static void cells(uint8_t w, uint8_t glyph, uint8_t colour)
{
    while (w--) {
        RIA.rw0 = glyph;
        RIA.rw0 = colour;
    }
}

static void plate_row(uint8_t col, uint8_t row, uint8_t w, uint8_t left, uint8_t mid, uint8_t behind)
{
    uint8_t colour = (uint8_t)(behind << 4) | C_TRIM;
    text(col, row, 0, "");      /* sets the address */
    cells(1, left, colour);
    cells(w - 2, mid, colour);
    cells(1, left + (left == G_LEFT ? 1 : 2), colour);
}

/* A plate with a brass edge for h rows of text. The edge is in the row above them and the row below */
void text_panel(uint8_t col, uint8_t row, uint8_t w, uint8_t h)
{
    plate_row(col, row - 1, w, G_TOP_L, G_TOP, C_TOP);
    for (; h; h--, row++)
        plate_row(col, row, w, G_LEFT, ' ', C_PANEL);
    plate_row(col, row, w, G_END_L, G_END, C_END);
}

/* A heading, two rows high */
void text_big(uint8_t col, uint8_t row, uint8_t glyph, uint8_t w)
{
    for (uint8_t half = 0; half < 2; half++) {
        text(col, row + half, 0, "");
        for (uint8_t k = 0; k < w; k++)
            cells(1, glyph++, C_PANEL << 4 | (C_BIG + half));
    }
}

void text_big_digit(uint8_t col, uint8_t row, uint8_t n)
{
    static const uint8_t digits[2] = {BIG_DIGITS};
    for (uint8_t half = 0; half < 2; half++, n += digits[1]) {
        text(col, row + half, 0, "");
        cells(1, digits[0] + n, C_PANEL << 4 | (C_BIG + half));
    }
}

/* A row across the screen */
void text_strip(uint8_t row, const char *s)
{
    text(0, row, 0, "");
    cells(TXT_COLS, ' ', C_STRIP << 4);
    text_centre(row, C_STRIP << 4 | C_GREY, s);
}

char *number(int32_t n)
{
    static char s[7];
    bool minus = n < 0;
    uint32_t v = (uint32_t)(minus ? -n : n);
    uint8_t k = 6;
    s[6] = 0;
    do {
        s[--k] = (char)('0' + (uint8_t)(v % 10));
        v /= 10;
    } while (v && k);
    if (minus && k)
        s[--k] = '-';
    while (k)
        s[--k] = ' ';
    return s;
}

/* ---------------------------------------------------------------- what only looks good */

#define FX 10
static uint8_t fx_pic[FX], fx_age[FX];  /* PIC_BLAST...; age counts frames, 0 is none */
static int16_t fx_x[FX], fx_y[FX];
static uint8_t splash[6], splash_x[6], splash_y[6], splashes;

void gfx_blast(uint8_t pic, int16_t x, int16_t y)
{
    static uint8_t next;
    if (old)
        return;
    next = next == FX - 1 ? 0 : next + 1;
    fx_pic[next] = pic;
    fx_age[next] = 1;
    fx_x[next] = x - pic_w[pic] / 2;
    fx_y[next] = y + pic_h[pic] / 2;
}

/* On the windscreen */
void gfx_splash(uint8_t kind)
{
    uint8_t n = kind == 2 ? 3 : 1;
    while (n--) {
        uint8_t k = splashes < 6 ? splashes++ : rnd() % 6;
        splash[k] = kind;
        splash_x[k] = rnd();
        splash_y[k] = rnd() & 127;
    }
}

void gfx_clear_fx(void)
{
    splashes = 0;
}

/* ---------------------------------------------------------------- sprites */

static uint8_t phase;
static int16_t view;        /* the camera, for the picture being made */

/* Straight to XRAM: nothing else may use RW0 while the list is written */
static NOINLINE void sprite(int16_t x, int16_t y, uint16_t img, uint16_t pal, uint8_t size, uint8_t attr)
{
    if (count >= SPRITES)
        return;
    count++;
    RIA.rw0 = (uint8_t)x;
    RIA.rw0 = (uint8_t)(x >> 8);
    RIA.rw0 = (uint8_t)y;
    RIA.rw0 = (uint8_t)(y >> 8);
    RIA.rw0 = (uint8_t)img;
    RIA.rw0 = (uint8_t)(img >> 8);
    RIA.rw0 = (uint8_t)pal;
    RIA.rw0 = (uint8_t)(pal >> 8);
    RIA.rw0 = size;
    RIA.rw0 = attr;
}

/* One of the things' pictures, its top left corner at x of the world and height y */
static NOINLINE void thing(uint8_t pic, uint8_t f, int16_t x, int16_t y, uint8_t pal, uint8_t flip)
{
    uint16_t img = ART(thing) + pic_at[pic];
    x -= view;
    if (x <= -32 || x >= 320)
        return;
    while (f--)
        img += pic_size[pic];
    sprite(x, TOP - y, img, PAL(pal), MODE5_SIZE(pic_w[pic], pic_h[pic]), MODE5_4BPP | flip);
}

#define HFLIP 0x10
#define VFLIP 0x20

/* Where object i is by now */
static NOINLINE int16_t between(int16_t is, int16_t was)
{
    int16_t d = is - was;
    if (d > 63 || d < -63)
        return is;
    return is - behind[phase][(uint8_t)d & 127];
}

static void plane(uint8_t i, int16_t x, int16_t y)
{
    uint8_t f, a = o_angle[i], flip = 0, o = o_orient[i] & 1, state = o_state[i];
    if (!i && ending == WINNER) {
        f = PLANE_SUN + 3 - (uint8_t)(end_count - 1) / 18;
        if (f < PLANE_SUN || f > PLANE_SUN + 3)
            f = PLANE_SUN + 3;
        f = PLANE_SUN * 2 + 3 - f;      /* the nearest first */
    } else if (state == FALLING && !(int8_t)(o_vx[i] >> 8) && (int8_t)(o_vy[i] >> 8) < 0) {
        f = PLANE_ABOVE;
        if (old) {
            f += o_orient[i] & 3;
        } else {                        /* a spin: its side, its top, its other side */
            uint8_t s = (blink >> 2) & 3;
            if (s & 1)
                f += 12;
            else
                f = 24;
            flip = s == 2 ? HFLIP : 0;
        }
    } else {
        int8_t turn = (int8_t)(((a - p_was_angle[i] + 8) & 15) - 8);
        bool rolls = o != (p_was_orient[i] & 1) && state == FLYING;
        if (rolls && !old && phase < 4 && turn < 3 && turn > -3) {
            f = PLANE_ABOVE + a;
        } else {
            f = a * 2;
            if (turn < 3 && turn > -3 && phase < 5)
                f -= phase < 2 ? turn * 2 : turn;
            f &= 31;
            if (o) {
                f = (32 - f) & 31;
                flip = VFLIP;
            }
        }
    }
    x -= view + 4;
    if (x <= -24 || x >= 320)
        return;
    if (!old && i && state == CRASHED)
        flip ^= 0;
    sprite(x, TOP - 4 - y, ART(plane) + (uint16_t)f * PLANE_BYTES, PAL(PAL_PLANE_US + i), MODE5_SIZE(24, 24), MODE5_4BPP | flip);
}

static const uint8_t flicker[4] = {0, 1, 2, 1};

void gfx_build(uint8_t p)
{
    phase = p;
    blink++;
    int16_t px = between(o_x[0], o_px[0]), py = between(o_y[0], o_py[0]);
    view = px - MID;
    if (view < 0)
        view = 0;
    if (view > WORLD - 320)
        view = WORLD - 320;
    cam = view;
    ground_from(view, 2);
    if (dug_n)
        ground_column(ring[dug[--dug_n]]);

    count = 0;
    RIA.addr0 = XRAM_SPR + (uint16_t)list * sizeof(mode5_csprite_t[SPRITES]);
    RIA.step0 = 1;
    int16_t l = view - 32, r = view + 320;
    for (uint8_t i = O_TARGET; i < O_FREE; i++) {
        if (o_x[i] < l || o_x[i] >= r || !o_type[i])
            continue;
        bool wreck = o_state[i] != STANDING;
        if (o_type[i] == T_OX) {
            thing(PIC_OX, wreck, o_x[i], o_y[i], PAL_OX, 0);
            continue;
        }
        const target0_t *t = &targets0[i - O_TARGET];
        thing(PIC_HANGAR + t->kind, wreck, o_x[i] - 4, o_y[i] + 8, o_side[i] ? PAL_THEIRS : PAL_OURS, t->mirror ? HFLIP : 0);
        if (wreck && !old) {
            uint8_t k = (uint8_t)((blink >> 3) + i) & 3;
            thing(PIC_FLAME, flicker[k], o_x[i] + 1, o_y[i] - 1, PAL_FX, k & 1 ? HFLIP : 0);
            thing(PIC_FLAME, flicker[(k + 1) & 3], o_x[i] + 9, o_y[i] - 3, PAL_FX, 0);
            uint8_t s = (uint8_t)(blink + i * 37) & 63;
            thing(PIC_PUFF, s >> 4, o_x[i] + 4 + (s >> 4), o_y[i] + 6 + (s >> 1), PAL_FX, 0);
        }
    }
    for (uint8_t pass = 0; pass < 2; pass++) /* smoke and flocks are behind the rest */
        for (uint8_t i = O_FREE; i < obj_end; i++) {
            uint8_t t = o_type[i];
            if (!t || (t == T_SMOKE || t == T_FLOCK) == pass || o_x[i] < l || o_x[i] >= r)
                continue;
            int16_t x = between(o_x[i], o_px[i]), y = between(o_y[i], o_py[i]);
            switch (t) {
            case T_SMOKE:
                thing(PIC_PUFF, old ? 0 : o_life[i] > 8 ? 0 : o_life[i] > 5 ? 1 : o_life[i] > 2 ? 2 : 3, x - 4, y + 3, PAL_FX, 0);
                break;
            case T_FLOCK:
                thing(PIC_FLOCK, o_orient[i], x, y, PAL_FX, 0);
                break;
            case T_BIRD:
                thing(PIC_BIRD, o_orient[i], x - 2, y + 1, PAL_FX, 0);
                break;
            case T_SHOT:
                thing(PIC_BULLET, o_owner[i] != 0, x - 1, y + 1, old && o_owner[i] ? PAL_THEIRS : PAL_FX, 0);
                break;
            case T_BOMB:
                thing(PIC_BOMB, o_orient[i], x, y, old ? PAL_OURS : PAL_FX, 0);
                break;
            case T_DEBRIS:
                thing(PIC_DEBRIS, o_orient[i], x, y, old ? (o_side[i] ? PAL_THEIRS : PAL_OURS) : PAL_FX, 0);
            }
        }
    for (uint8_t i = PLANES; i--;) {
        if (o_state[i] == FINISHED)
            continue;
        int16_t x = i ? between(o_x[i], o_px[i]) : px, y = i ? between(o_y[i], o_py[i]) : py;
        if (p_firing[i] != NONE && phase < 3 && !old && o_state[i] == FLYING) { /* at the gun */
            static const int8_t fx[16] = {13, 12, 9, 5, 0, -5, -9, -12, -13, -12, -9, -5, 0, 5, 9, 12};
            thing(PIC_FLASH, blink & 1, x + 4 + fx[o_angle[i]], y - 4 + fx[(o_angle[i] - 4) & 15], PAL_FX, 0);
        }
        plane(i, x, y);
    }
    for (uint8_t k = 0; k < FX; k++) {
        if (!fx_age[k])
            continue;
        uint8_t f = fx_age[k] >> 2;
        if (f >= (fx_pic[k] == PIC_BLAST ? 7 : 2)) {
            fx_age[k] = 0;
            continue;
        }
        fx_age[k]++;
        thing(fx_pic[k], f, fx_x[k], fx_y[k], PAL_FX, 0);
    }
    for (uint8_t k = 0; k < splashes; k++)
        sprite(24 + splash_x[k], 20 + splash_y[k], ART(thing) + pic_at[PIC_SPLASH] + splash[k] * 128, PAL(old ? (splash[k] ? PAL_THEIRS : PAL_OURS) : PAL_FX), MODE5_SIZE(16, 16), MODE5_4BPP);
    shown_list = list;
    shown_count = count;
    list ^= 1;
}

void gfx_show(void)
{
    uint16_t at = XRAM_SPR + (uint16_t)shown_list * sizeof(mode5_csprite_t[SPRITES]);
    xreg_vga_mode5(MODE5_CUSTOM, at, shown_count, 1, 0, PLAY_H);
    if (cam != shown_cam) {
        shown_cam = cam;
        xram0_poke16(XRAM_GROUND + offsetof(mode2_config_t, x_pos_px), (uint16_t)-(int16_t)((uint16_t)cam % (GROUND_COLS * 8)));
        uint16_t clouds = (uint16_t)-(cam >> 3), hills = (uint16_t)-(cam >> 2);
        at = XRAM_SKY + offsetof(mode2_config_t, x_pos_px);
        for (uint8_t r = 0; r < BANDS; r++) {
            xram0_poke16(at, r < 10 ? clouds : hills);
            at += sizeof(mode2_config_t);
        }
    }
    if (!old) {                         /* the propellers: one half, then the other */
        static uint8_t half;
        half ^= 1;
        for (uint8_t i = 0; i < PLANES; i++) {
            uint16_t c = PAL(PAL_PLANE_US + i);
            xram0_poke16(c + (half ? PROP_A : PROP_B) * 2, 20 | 0x20 | 19 << 6 | 17u << 11);
            xram0_poke16(c + (half ? PROP_B : PROP_A) * 2, 0);
        }
    }
}
