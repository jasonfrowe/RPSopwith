/*
 * The war: a port of Sopwith's rules, from SDL Sopwith (swmove.c, swauto.c, swcollsn.c, swinit.c), step for step. Its numbers are the
 * original's: speeds, how a plane stalls, how a bomb falls, how the enemy flies. Only what one player alone needs is here.
 * Copyright (C) 1984-2000 David L. Clark, 2001-2005 Simon Howard; this port under the same GNU GPL, version 2 or later.
 */
#include <stdlib.h>
#include <string.h>
#include "engine.h"
#include "game.h"
#include "sfx.h"

#ifdef CALM /* tests/original: debris flies by chance, so there it hits nothing, in both games */
#define HITS ||
#else
#define HITS &&
#endif
#define MIN_SPEED 4
#define MAX_SPEED 8
#define CRASH_COUNT 10
#define FALL_COUNT 10
#define STALL_COUNT 6
#define TARGET_HIT 10
#define SHOT_SPEED 10
#define SHOT_LIFE 10
#define BOMB_LIFE 5
#define DEBRIS_LIFE 3
#define SMOKE_LIFE 10
#define BIRD_LIFE 4
#define FLOCK_LIFE 5
#define NEAR (150 * 150)
#define CLOSE 32
#define HOME 16
#define SAFE_RESET 32
#define FAR_AWAY 32767

uint8_t o_type[NOBJ], o_state[NOBJ], o_angle[NOBJ], o_orient[NOBJ], o_sym[NOBJ], o_side[NOBJ], o_owner[NOBJ];
int8_t o_life[NOBJ], o_hit[NOBJ];
int16_t o_x[NOBJ], o_y[NOBJ], o_vx[NOBJ], o_vy[NOBJ], o_px[NOBJ], o_py[NOBJ];
static uint8_t o_lx[NOBJ], o_ly[NOBJ]; /* 256ths of a line */
uint8_t obj_end;

int16_t p_fuel[PLANES];
uint8_t p_rounds, p_bombs, p_speed[PLANES], p_accel[PLANES], p_at_home[PLANES], p_going_home;
uint8_t p_was_angle[PLANES], p_was_orient[PLANES], p_firing[PLANES];
static int8_t p_flaps[PLANES];
static uint8_t p_target[PLANES], p_ending[PLANES], p_home_y[PLANES];
static bool p_bombing;
static uint8_t bomb_delay;

uint8_t ground[WORLD];
uint8_t mode, level, ending, end_count, crashes, targets_left;
static uint8_t ours_left;
int32_t score;
bool level_over;
uint16_t steps;
static uint8_t min_speed, max_speed;
static int16_t target_range;
static uint8_t course; /* the autopilot's wavering */

static const int16_t sines[ANGLES] = {0, 98, 181, 237, 256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98};
#define SIN(a) sines[(uint8_t)(a) & 15]
#define COS(a) sines[(uint8_t)((a) + 4) & 15]
#define DX(i) ((int8_t)(o_vx[i] >> 8))
#define DY(i) ((int8_t)(o_vy[i] >> 8))
#define ONE 256

static uint16_t seed = 7491;
uint8_t rnd(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}

static NOINLINE int16_t away(int16_t a, int16_t b)
{
    return a < b ? b - a : a - b;
}

/* A sound at x, if it's near enough to hear */
static void noise(uint8_t id, uint8_t priority, int16_t x)
{
    if (away(x, o_x[0]) < 360)
        sfx_play(id, priority);
}

static NOINLINE void go(uint8_t i, uint8_t speed, uint8_t angle)
{
    o_vx[i] = speed * COS(angle);
    o_vy[i] = speed * SIN(angle);
}

static NOINLINE void move1(int16_t *at, uint8_t *part, int16_t v)
{
    uint16_t sum = (uint16_t)*part + (uint8_t)v;
    *part = (uint8_t)sum;
    *at += (int8_t)(v >> 8) + (int8_t)(sum >> 8);
}

static NOINLINE void move(uint8_t i)
{
    move1(&o_x[i], &o_lx[i], o_vx[i]);
    if (o_x[i] < 0)
        o_x[i] = 0;
    if (o_x[i] > WORLD - 10)
        o_x[i] = WORLD - 10;
    move1(&o_y[i], &o_ly[i], o_vy[i]);
}

static NOINLINE uint8_t new_object(uint8_t type)
{
    for (uint8_t i = O_FREE; i < NOBJ; i++) {
        if (o_type[i])
            continue;
        o_type[i] = type;
        o_vx[i] = o_vy[i] = 0;
        o_lx[i] = o_ly[i] = o_orient[i] = o_state[i] = 0;
        o_side[i] = NONE;
        if (i >= obj_end)
            obj_end = i + 1;
        return i;
    }
    return NONE;
}

static void place(uint8_t i, int16_t x, int16_t y)
{
    o_x[i] = o_px[i] = x;
    o_y[i] = o_py[i] = y;
}

/* ---------------------------------------------------------------- what's hit */

/* Is there anything of i's picture at that pixel? x to the right from its left edge, y down from its top */
static bool solid(uint8_t sym, int16_t x, int16_t y)
{
    static const uint16_t bit[16] = {0x8000, 0x4000, 0x2000, 0x1000, 0x800, 0x400, 0x200, 0x100, 0x80, 0x40, 0x20, 0x10, 8, 4, 2, 1};
    if ((uint16_t)x >= sym_w[sym] || (uint16_t)y >= sym_h[sym])
        return false;
    return sym_rows[sym][(uint8_t)y] & bit[(uint8_t)x];
}

/* a is no further to the right than b */
static NOINLINE bool touching(uint8_t a, uint8_t b)
{
    if ((o_type[a] == T_PLANE && o_state[a] >= FINISHED) || (o_type[b] == T_PLANE && o_state[b] >= FINISHED) || (o_type[a] == T_DEBRIS HITS o_type[b] == T_DEBRIS))
        return false;
    uint8_t dx = (uint8_t)(o_x[b] - o_x[a]), sa = o_sym[a], sb = o_sym[b];
    int16_t dy = o_y[a] - o_y[b];       /* b is that much lower */
    if (dy >= sym_h[sa] || -dy >= sym_h[sb])
        return false;
    if (sb == SYM_DOT)
        return solid(sa, dx, dy);
    const uint16_t *ra = sym_rows[sa], *rb = sym_rows[sb];
    uint8_t ha = sym_h[sa], hb = sym_h[sb];
    if (dy > 0) {
        ra += (uint8_t)dy;
        ha -= (uint8_t)dy;
    } else {
        rb += (uint8_t)-dy;
        hb -= (uint8_t)-dy;
    }
    for (uint8_t n = ha < hb ? ha : hb; n; n--)
        if (*ra++ & (*rb++ >> dx))
            return true;
    return false;
}

/* ---------------------------------------------------------------- new things */

static void hit_plane(uint8_t i)
{
    o_vx[i] &= 0xFF00;
    o_vy[i] &= 0xFF00;
    o_hit[i] = FALL_COUNT;
    o_state[i] = FALLING;
    p_at_home[i] = false;
}

/* Points for us if it was theirs, off if it was ours or nobody's */
static void points(uint8_t side, int16_t n)
{
    if (mode == DEMO)
        return;
    score += side == 1 ? n : -n;
}

static void shot(uint8_t from, uint8_t at)
{
    int16_t vx, vy;
    uint8_t speed = SHOT_SPEED + level;
    if (at == NONE) {
        if (!from && mode != DEMO) {
            if (!p_rounds)
                return;
            if (mode != NOVICE)
                p_rounds--;
        }
        speed += p_speed[from];
        vx = speed * COS(o_angle[from]);
        vy = speed * SIN(o_angle[from]);
    } else {                            /* aimed at where it will be */
        int16_t dx = o_x[at] + DX(at) * 4 - o_x[from], dy = o_y[at] + DY(at) * 4 - o_y[from];
        int16_t ax = abs(dx), ay = abs(dy);
        ay += ay >> 1;
        if (ax > 100 || ay > 100)
            return;
        int16_t r = ax < ay ? (7 * ay + 4 * ax) / 8 : (7 * ax + 4 * ay) / 8;
        if (r < 1)
            return;
        vx = dx * speed / r * ONE;
        vy = dy * speed / r * ONE;
    }
    uint8_t i = new_object(T_SHOT);
    if (i == NONE)
        return;
    o_vx[i] = vx;
    o_vy[i] = vy;
    place(i, o_x[from] + 8, o_y[from] - 8);
    if (from < PLANES) {
        o_lx[i] = o_lx[from];
        o_ly[i] = o_ly[from];
    }
    o_life[i] = SHOT_LIFE;
    o_owner[i] = from;
    o_sym[i] = SYM_DOT;
    /* It starts clear of whoever fires it */
    int16_t sx = o_x[from], sy = o_y[from];
    uint8_t lx = o_lx[from], ly = o_ly[from];
    if (from < PLANES) {
        move1(&sx, &lx, o_vx[from]);
        move1(&sy, &ly, o_vy[from]);
    }
    for (uint8_t n = 12; n; n--) {
        int16_t x = o_x[i], y = o_y[i];
        lx = o_lx[i];
        ly = o_ly[i];
        move1(&x, &lx, vx);
        move1(&y, &ly, vy);
        if (!solid(o_sym[from], x - sx, sy - y))
            break;
        o_x[i] += vx < 0 ? -2 : 2;
        o_y[i] += vy < 0 ? -2 : 2;
    }
    o_px[i] = o_x[i];
    o_py[i] = o_y[i];
    if (!from)
        sfx_play(SFX_GUN, SFX_PRI_LOW);
    else
        noise(SFX_FLAK, SFX_PRI_LOW, o_x[from]);
}

static void bomb(void)
{
    if (bomb_delay || !p_bombs)
        return;
    uint8_t i = new_object(T_BOMB);
    if (i == NONE)
        return;
    if (mode != NOVICE)
        p_bombs--;
    bomb_delay = 10;
    o_vx[i] = o_vx[0] & 0xFF00;
    o_vy[i] = o_vy[0] & 0xFF00;
    uint8_t a = o_angle[0] + (o_orient[0] ? 4 : 12);
    place(i, o_x[0] + ((COS(a) * 10) >> 8) + 4, o_y[0] + ((SIN(a) * 10) >> 8) - 4);
    o_life[i] = BOMB_LIFE;
    o_owner[i] = 0;
    o_side[i] = 0;
    o_sym[i] = SYM_BOMB;
    sfx_play(SFX_DROP, SFX_PRI_HIT);
}

/* The bits of whatever i was. What burns flies further */
static void explode(uint8_t i, bool small)
{
    uint8_t type = o_type[i];
    bool oil = type == T_TARGET && o_orient[i] == OIL;
    uint8_t w = type == T_BOMB ? 4 : 8;
    int16_t x = o_x[i] + w, y = o_y[i] + w;
    int8_t vx = DX(i) >> 2, vy = DY(i) >> 2;
    uint8_t every = oil ? 1 : small ? 6 : 2, speed = oil ? min_speed + 4 : (rnd() & 7) == 7 ? min_speed : min_speed >> 1;
    bool man = type == T_PLANE && o_state[i] == FLYING;
    gfx_blast(PIC_BLAST, x, o_y[i] - w);
    if (type == T_BOMB)
        noise(SFX_BOOM, SFX_PRI_HIT, x);
    else
        noise(oil ? SFX_BLAZE : SFX_CRASH, oil ? SFX_PRI_TOP : SFX_PRI_EVENT, x);
    for (uint8_t a = 1; a <= 15; a += every) {
        uint8_t d = new_object(T_DEBRIS);
        if (d == NONE)
            return;
        go(d, speed, a);
        o_vx[d] += vx * ONE;
        o_vy[d] += vy * ONE;
        place(d, x + DX(d), y + DY(d));
        o_life[d] = DEBRIS_LIFE;
        uint8_t kind = rnd() & 7;
        if (man && (!kind || kind == 7)) {      /* he jumps */
            kind = 0;
            man = false;
            o_vx[d] = vx * ONE;
            o_vy[d] = -(int16_t)min_speed * ONE;
        }
        o_orient[d] = kind;
        o_side[d] = o_side[i];
        o_sym[d] = SYM_DEBRIS + kind;
        o_owner[d] = i;
    }
}

static void bird(uint8_t flock, uint8_t k)
{
    static const uint8_t bx[8] = {8, 3, 0, 6, 7, 14, 10, 12}, by[8] = {16, 1, 8, 3, 12, 10, 7, 14};
    static const int8_t vx[8] = {-2, 2, -3, 3, -1, 1, 0, 0}, vy[8] = {-1, -2, -1, -2, -1, -2, -1, -2};
    uint8_t i = new_object(T_BIRD);
    if (i == NONE)
        return;
    place(i, o_x[flock] + bx[k], o_y[flock] - by[k]);
    o_vx[i] = vx[k] * ONE;
    o_vy[i] = vy[k] * ONE;
    o_life[i] = BIRD_LIFE;
    o_sym[i] = SYM_BIRD;
}

/* ---------------------------------------------------------------- planes */

static void plane_home(uint8_t i, bool new)
{
    const plane0_t *h = &planes0[i];
    uint8_t top = 0;
    for (uint16_t x = h->x; x <= h->x + 20; x++)
        if (ground[x] > top)
            top = ground[x];
    if (new || o_state[i] == CRASHED) {
        if (!i) {
            p_rounds = MAX_ROUNDS;
            p_bombs = MAX_BOMBS;
        }
        p_fuel[i] = MAX_FUEL;
    }
    o_type[i] = T_PLANE;
    o_side[i] = i ? 1 : 0;
    p_home_y[i] = top + 13;
    place(i, h->x, top + 13);
    o_vx[i] = o_vy[i] = 0;
    o_lx[i] = o_ly[i] = p_speed[i] = p_accel[i] = 0;
    p_flaps[i] = o_hit[i] = 0;
    o_orient[i] = p_was_orient[i] = h->orient;
    o_angle[i] = p_was_angle[i] = h->orient ? 8 : 0;
    o_sym[i] = SYM_PLANE + (h->orient ? 16 + 8 : 0);
    p_target[i] = p_firing[i] = NONE;
    p_at_home[i] = true;
    if (!i) {
        p_going_home = p_bombing = false;
        bomb_delay = 0;
        gfx_clear_fx();
    }
    o_state[i] = i && mode <= EXPERT ? FINISHED : FLYING;
}

static bool can_fly(uint8_t i)
{
    return o_state[i] <= STALLED;
}

/* ---------------------------------------------------------------- the autopilot: the enemy's, and ours for the way home */

static NOINLINE int16_t square(int16_t n)
{
    return n * n;
}

/* The distance squared; or if it's far, about minus the distance */
static NOINLINE int16_t range(int16_t x, int16_t y, int16_t ax, int16_t ay)
{
    int16_t dy = away(y, ay), dx = away(x, ax);
    dy += dy >> 1;
    if (dx < 125 && dy < 125)
        return square(dx) + square(dy);
    if (dx < dy) {
        int16_t t = dx;
        dx = dy;
        dy = t;
    }
    return -((7 * dx + (dy << 2)) >> 3);
}

/* Would a shot from i hit plane t? */
static bool good_shot(uint8_t i, uint8_t t)
{
    int16_t x = o_x[i] + 8, y = o_y[i] - 8, tx = o_x[t], ty = o_y[t];
    uint8_t lx = o_lx[i], ly = o_ly[i], tlx = o_lx[t], tly = o_ly[t];
    uint8_t speed = p_speed[i] + SHOT_SPEED, angle = o_angle[t];
    int16_t vx = speed * COS(o_angle[i]), vy = speed * SIN(o_angle[i]), tvx = o_vx[t], tvy = o_vy[t], last = NEAR;
    int8_t turn = o_state[t] == FLYING ? (o_orient[t] ? -p_flaps[t] : p_flaps[t]) : 0;
    for (uint8_t n = SHOT_LIFE; n; n--) {
        move1(&x, &lx, vx);
        move1(&y, &ly, vy);
        if (turn) {
            angle += turn;
            tvx = p_speed[t] * COS(angle);
            tvy = p_speed[t] * SIN(angle);
        }
        move1(&tx, &tlx, tvx);
        move1(&ty, &tly, tvy);
        int16_t r = range(x, y, tx, ty);
        if (r < 0 || r > last)
            return false;
        if (x >= tx && x < tx + 16 && y <= ty && y > ty - 16)
            return true;
    }
    return false;
}

static bool in_home_range(uint8_t i, int16_t x, int16_t y)
{
    return away(x, planes0[i].x) < HOME && away(y, p_home_y[i]) < HOME;
}

/* Is it going to hit the ground, or something on it? dy: 256ths a step */
static bool too_low(uint8_t i, int16_t x, int16_t y, int16_t alt, int16_t dy)
{
    if (alt > 50)
        return false;
    uint8_t ahead = (!i && p_going_home) && in_home_range(i, x, y) ? 1 : 3;
    if (alt + dy * ahead / 256 < 8) /* (towards 0, as the original rounds) */
        return true;
    int16_t left = x - 32, right = x + 32;
    for (uint8_t t = O_TARGET; t < O_FREE; t++) {
        if (!o_type[t] || o_x[t] < left || o_x[t] > right)
            continue;
        if (y <= o_y[t] + (o_state[t] == STANDING ? 16 : 8))
            return true;
    }
    return false;
}

static void aim(uint8_t i, int16_t ax, int16_t ay, uint8_t target)
{
    static const int8_t tries[3] = {0, -1, 1};
    int16_t r[3], alt[3];
    bool crash[3];
    if (o_state[i] == STALLED && o_angle[i] != 12) {
        p_flaps[i] = -1;
        p_accel[i] = MAX_THROTTLE;
        return;
    }
    int16_t x = o_x[i], y = o_y[i], dx = x - ax;
    if (dx <= 160 && dx >= -160) {
        o_hit[i] = 0;
    } else {                            /* the long way: up first, and round if it's behind us */
        target = NONE;
        if (DX(i) && (dx < 0) == (DX(i) < 0)) {
            if (!o_hit[i])
                o_hit[i] = y > MAX_Y - 50 ? 2 : 1;
            ax = x;
            ay = o_hit[i] == 1 ? y + 25 : y - 25;
        } else {
            o_hit[i] = 0;
            ax = x + (dx < 0 ? 150 : -150);
            ay = y + 100;
            if (ay > MAX_Y - 50 - course)
                ay = MAX_Y - 50 - course;
        }
        dx = x - ax;
    }
    if (p_speed[i]) {                   /* a nudge onto the line */
        int16_t dy = y - ay;
        if (dy && dy < 6 && dy > -6)
            o_y[i] = y += dy < 0 ? 1 : -1;
        else if (dx && dx < 6 && dx > -6)
            o_x[i] = x += dx < 0 ? 1 : -1;
    }
    uint8_t speed = p_speed[i] + 1;
    if (speed > max_speed)
        speed = max_speed;
    else if (speed < min_speed)
        speed = min_speed;
    for (uint8_t k = 0; k < 3; k++) {
        uint8_t a = o_angle[i] + (o_orient[i] ? -tries[k] : tries[k]);
        int16_t nx = x, ny = y, vy = speed * SIN(a);
        uint8_t lx = o_lx[i], ly = o_ly[i];
        move1(&nx, &lx, speed * COS(a));
        move1(&ny, &ly, vy);
        if (nx < 0)
            nx = 0;
        if (nx > WORLD - 10)
            nx = WORLD - 10;
        r[k] = range(nx, ny, ax, ay);
        alt[k] = ny - ground0[nx + 8];
        crash[k] = too_low(i, nx, ny, alt[k], vy);
    }
    if (target != NONE && good_shot(i, target))
        p_firing[i] = target;

    int16_t best = FAR_AWAY;
    uint8_t n = 0;
    for (uint8_t k = 0; k < 3; k++)
        if (r[k] >= 0 && r[k] < best && !crash[k]) {
            best = r[k];
            n = k;
        }
    if (best == FAR_AWAY) {
        best = -FAR_AWAY;
        for (uint8_t k = 0; k < 3; k++)
            if (r[k] < 0 && r[k] > best && !crash[k]) {
                best = r[k];
                n = k;
            }
    }
    if (p_speed[i] < min_speed)
        p_accel[i] = MAX_THROTTLE;
    if (best == -FAR_AWAY) {            /* nowhere's safe: whichever is highest */
        if (p_accel[i])
            p_accel[i]--;
        n = 0;
        int16_t top = alt[0];
        if (alt[1] > alt[0]) {
            top = alt[1];
            n = 1;
        }
        if (alt[2] > top)
            n = 2;
    } else if (p_accel[i] < MAX_THROTTLE) {
        p_accel[i]++;
    }
    p_flaps[i] = tries[n];
    if (!p_flaps[i] && p_speed[i])
        o_orient[i] = DX(i) < 0;
}

static void waver(void)
{
    course = (steps & 31) < 16 ? 16 : 0;
}

static void go_home(uint8_t i)
{
    if (p_at_home[i])
        return;
    waver();
    if (in_home_range(i, o_x[i], o_y[i])) {
        if (!i && mode != DEMO)
            sfx_play(SFX_LAND, SFX_PRI_EVENT);
        plane_home(i, false);
    } else {
        aim(i, planes0[i].x, p_home_y[i], NONE);
    }
}

static void think(uint8_t i)
{
    p_firing[i] = NONE;
    p_flaps[i] = 0;
    if (!can_fly(i))
        return;
    if (p_ending[i]) {
        go_home(i);
        return;
    }
    waver();
    uint8_t t = p_target[i];
    if (!i) {                           /* the demo: whoever's nearest */
        int16_t best = 500;
        t = NONE;
        for (uint8_t k = 1; k < PLANES; k++)
            if (o_state[k] == FLYING && !p_at_home[k] && away(o_x[k], o_x[0]) < best) {
                best = away(o_x[k], o_x[0]);
                t = k;
            }
    }
    if (t != NONE) {
        if (p_speed[t])
            aim(i, o_x[t] - (COS(o_angle[t]) >> 3), o_y[t] - (SIN(o_angle[t]) >> 3), t); /* CLOSE behind it */
        else
            aim(i, o_x[t], o_y[t] + 4, t);
    } else if (!p_at_home[i] || !i) {
        int16_t x = planes0[i].x;
        x = x < WORLD / 3 ? WORLD / 3 : x > 2 * WORLD / 3 ? 2 * WORLD / 3 : x;
        aim(i, course + x, MAX_Y - 50 - (course >> 1), NONE);
    }
    p_target[i] = NONE;
}

/* ---------------------------------------------------------------- the end */

static void end_game(bool won)
{
    if (ending)
        return;
    if (won)                            /* theirs go home. If we lose they fly on */
        for (uint8_t i = 1; i < PLANES; i++)
            p_ending[i] = LOSER;
    if (won && (crashes < MAX_CRASH - 1 || (crashes < MAX_CRASH && can_fly(0)))) {
        ending = p_ending[0] = WINNER;
        end_count = 72;
        o_vx[0] = o_vy[0] = 0;
        o_state[0] = FLYING;
        p_fuel[0] = MAX_FUEL;
        p_speed[0] = MIN_SPEED;
    } else {
        ending = p_ending[0] = LOSER;
        end_count = 20;
    }
}

/* ---------------------------------------------------------------- a step of a plane */

static void stall(uint8_t i)
{
    o_vx[i] = o_vy[i] = 0;
    o_orient[i] = p_speed[i] = 0;
    o_angle[i] = 14;
    o_hit[i] = STALL_COUNT;
    o_state[i] = STALLED;
    p_at_home[i] = false;
    if (!i)
        sfx_play(SFX_STALL, SFX_PRI_EVENT);
}

/* Which way it falls, in 8 */
static uint8_t falling_angle(uint8_t i)
{
    int8_t dx = DX(i), dy = DY(i);
    if (!dx)
        return dy > 0 ? 2 : 6;
    if (dx > 0)
        return dy < 0 ? 7 : dy > 0;
    return dy < 0 ? 5 : dy > 0 ? 3 : 4;
}

static void slower_x(uint8_t i)
{
    if (DX(i) < 0)
        o_vx[i] += ONE;
    else if (DX(i) > 0)
        o_vx[i] -= ONE;
}

static bool top_up(uint8_t n)
{
    return n < MAX_BOMBS && steps % 20 == 0;
}

static void move_plane(uint8_t i)
{
    static const int8_t gravity[ANGLES] = {0, -1, -2, -3, -4, -3, -2, -1, 0, 1, 2, 3, 4, 3, 2, 1};
    bool stalled;
again:
    switch (o_state[i]) {
    case FINISHED:
        return;
    case CRASHED:
        o_hit[i]--;
        break;
    case FALLING:
        o_hit[i] -= 2;
        if (DY(i) < 0 && DX(i)) {
            if ((o_orient[i] & 1) ^ (DX(i) < 0))
                o_hit[i] -= p_flaps[i];
            else
                o_hit[i] += p_flaps[i];
        }
        if (o_hit[i] <= 0) {
            if (DY(i) < 0) {
                if (DX(i))
                    slower_x(i);
                else
                    o_orient[i]++;
            }
            if (DY(i) > -10)
                o_vy[i] -= ONE;
            o_hit[i] = FALL_COUNT;
        }
        o_angle[i] = falling_angle(i) * 2;
        break;
    case STALLED:
        stalled = o_angle[i] != 12 || p_speed[i] < min_speed;
        if (!stalled)
            o_state[i] = FLYING;
        goto controlled;
    case FLYING:
        stalled = o_y[i] >= MAX_Y;
        if (stalled) {
            if (mode == NOVICE) {
                o_angle[i] = 12;
                stalled = false;
            } else {
                stall(i);
            }
        }
    controlled:
        if (p_ending[i] == WINNER && !i)
            break;                      /* into the sun */
        if (p_fuel[i] <= 0 && !p_at_home[i]) {
            hit_plane(i);
            points(o_side[i], 50);
            goto again;
        }
        if (p_firing[i] != NONE)
            shot(i, NONE);
        if (!i && p_bombing)
            bomb();

        uint8_t angle = o_angle[i];
        int8_t speed = (int8_t)p_speed[i];
        bool update = p_flaps[i];
        angle = (angle + (o_orient[i] ? -p_flaps[i] : p_flaps[i])) & 15;
        if (!(steps & 3)) {
            if (!stalled && speed < min_speed && mode != NOVICE) {
                speed--;
                update = true;
            } else {
                int8_t limit = (int8_t)(min_speed + p_accel[i]) + gravity[angle];
                if (speed != limit) {
                    speed += speed < limit ? 1 : -1;
                    update = true;
                }
            }
        }
        if (update) {
            if (p_at_home[i]) {
                speed = p_accel[i] || p_flaps[i] ? (int8_t)min_speed : 0;
            } else if (speed <= 0 && !stalled) {
                if (mode == NOVICE) {
                    speed = 1;
                } else {
                    stall(i);
                    goto again;
                }
            }
            p_speed[i] = (uint8_t)speed;
            o_angle[i] = angle;
            if (stalled) {
                o_vx[i] = 0;
                o_vy[i] = -(int16_t)speed * ONE;
            } else {
                go(i, p_speed[i], angle);
            }
        }
        if (stalled && --o_hit[i] <= 0) {
            o_orient[i] = !o_orient[i];
            o_angle[i] = (24 - o_angle[i]) & 15;
            o_hit[i] = STALL_COUNT;
        }
        if (!i || p_fuel[i] > 100)
            p_fuel[i] -= p_speed[i];
        if (p_speed[i])
            p_at_home[i] = false;
    }

    if (o_state[i] == FALLING && !DX(i) && DY(i) < 0)
        o_sym[i] = SYM_SPIN + (o_orient[i] & 3);
    else
        o_sym[i] = SYM_PLANE + (o_orient[i] & 1 ? 16 : 0) + o_angle[i];

    move(i);
    if (o_x[i] > WORLD - 16)
        o_x[i] = WORLD - 16;

    if (!i && !ending && can_fly(0))    /* those whose land it is come up */
        for (uint8_t k = 1; k < PLANES; k++)
            if (o_state[k] != FINISHED && (uint16_t)o_x[0] >= planes0[k].left && (uint16_t)o_x[0] <= planes0[k].right)
                p_target[k] = 0;

    if (!i) {
        if (bomb_delay)
            bomb_delay--;
        if (p_at_home[0] && o_state[0] == FLYING) {
            bool more = false;
            if (p_fuel[0] < MAX_FUEL) {
                p_fuel[0] = p_fuel[0] > MAX_FUEL - 90 ? MAX_FUEL : p_fuel[0] + 90;
                more = true;
            }
            if (p_rounds < MAX_ROUNDS) {
                p_rounds = p_rounds > MAX_ROUNDS - 2 ? MAX_ROUNDS : p_rounds + 2;
                more = true;
            }
            if (top_up(p_bombs))
                p_bombs++;
            if (more && steps % 3 == 0)
                sfx_play(SFX_FILL, SFX_PRI_LOW);
        }
    }
    if (o_state[i] == FALLING && o_y[i] >= 0 && o_y[i] < MAX_Y) {
        uint8_t s = new_object(T_SMOKE);
        if (s != NONE) {
            place(s, o_x[i] + 8, o_y[i] - 8);
            o_life[s] = SMOKE_LIFE;
            o_owner[s] = i;
        }
    }
}

static void our_plane(uint8_t keys)
{
    if (ending && end_count && --end_count == 0) {
        level_over = true;
        return;
    }
    p_flaps[0] = 0;
    p_bombing = false;
    p_firing[0] = NONE;
    uint8_t state = o_state[0];
    if (state != CRASHED) {
        if (state != FALLING) {
            if (ending) {
                if (ending == LOSER)
                    go_home(0);
                goto moved;
            }
            if ((keys & K_HOME) && state == FLYING)
                p_going_home = true;
        }
        if (keys & (K_PULL | K_PUSH | K_SLOWER | K_FASTER))
            p_going_home = false;
        if (keys & K_PULL)
            p_flaps[0]++;
        if (keys & K_PUSH)
            p_flaps[0]--;
        if ((keys & K_FLIP) && !p_at_home[0]) {
            o_orient[0] = !o_orient[0];
            p_going_home = false;
            if (state != FALLING)
                sfx_play(SFX_FLIP, SFX_PRI_LOW);
        }
        if ((keys & K_SLOWER) && p_accel[0])
            p_accel[0]--;
        if ((keys & K_FASTER) && p_accel[0] < MAX_THROTTLE)
            p_accel[0]++;
        if (keys & K_FIRE)
            p_firing[0] = 0;
        p_bombing = keys & K_BOMB;
        if (p_going_home)
            go_home(0);
    }
moved:
    if (o_state[0] == CRASHED && o_hit[0] <= 0) {
        crashes++;
        if (ending != WINNER && crashes >= MAX_CRASH) {
            end_game(false);
        } else {
            plane_home(0, false);
            if (ending == WINNER) {
                p_speed[0] = MIN_SPEED;
                p_ending[0] = WINNER;
            }
        }
    }
    move_plane(0);
}

static void their_plane(uint8_t i)
{
    think(i);
    if (o_state[i] == CRASHED) {
        p_firing[i] = NONE;
        if (o_hit[i] <= 0 && (!p_ending[i] || mode == DEMO))
            plane_home(i, false);
    }
    move_plane(i);
}

/* ---------------------------------------------------------------- a step of everything else */

static void fall(uint8_t i, int8_t again, int8_t most)
{
    if (--o_life[i] > 0)
        return;
    if (DY(i) < 0)
        slower_x(i);
    if (DY(i) > most)
        o_vy[i] -= ONE;
    o_life[i] = again;
}

static bool in_world(uint8_t i)
{
    return o_x[i] >= 0 && o_x[i] < WORLD;
}

static void gone(uint8_t i)
{
    o_type[i] = T_NONE;
}

static void move_target(uint8_t i)
{
    if (o_hit[i])
        o_hit[i]--;
    if (o_state[i] != STANDING || !level || (level == 1 && !(steps & 1)) || mode == DEMO || !o_side[i] || !can_fly(0))
        return;
    int16_t r = range(o_x[i], o_y[i], o_x[0], o_y[0]);
    if (r > 0 && r < target_range)
        shot(i, 0);
}

static bool wall(uint8_t i, int8_t way)
{
    int16_t x = o_x[i];
    for (uint8_t n = 20; n; n--) {
        if (x < 0 || x >= WORLD || ground[x] > o_y[i] + 10)
            return true;
        x += way < 0 ? -1 : 1;
    }
    return false;
}

static void move_other(uint8_t i)
{
    switch (o_type[i]) {
    case T_SHOT:
        if (--o_life[i] <= 0) {
            gone(i);
            return;
        }
        move(i);
        if (!in_world(i) || o_y[i] <= ground[o_x[i]] || o_y[i] >= MAX_Y)
            gone(i);
        break;
    case T_BOMB:
        if (o_life[i] < 0) {
            gone(i);
            return;
        }
        fall(i, BOMB_LIFE, -10);
        if (DY(i) <= 0 && !o_state[i]) {
            o_state[i] = 1;
            sfx_play(SFX_WHISTLE, SFX_PRI_HIT);
        }
        move(i);
        if (o_y[i] < 0) {
            gone(i);
            return;
        }
        o_orient[i] = falling_angle(i);
        o_sym[i] = SYM_BOMB + o_orient[i];
        break;
    case T_DEBRIS:
        if (o_life[i] < 0) {
            gone(i);
            return;
        }
        fall(i, DEBRIS_LIFE, o_orient[i] ? -10 : -(int8_t)min_speed);
        move(i);
        if (o_y[i] <= ground[o_x[i]])
            gone(i);
        break;
    case T_SMOKE:
        if (--o_life[i] <= 0 || can_fly(o_owner[i]))
            gone(i);
        break;
    case T_FLOCK:
        if (o_life[i] == -1) {
            gone(i);
            return;
        }
        if (--o_life[i] <= 0) {
            o_orient[i] = !o_orient[i];
            o_life[i] = FLOCK_LIFE;
        }
        if (o_x[i] < FLOCK_L)
            o_vx[i] = 2 * ONE;
        else if (o_x[i] > FLOCK_R)
            o_vx[i] = -2 * ONE;
        move(i);
        o_sym[i] = SYM_FLOCK + o_orient[i];
        break;
    case T_BIRD:
        if (o_life[i] == -1) {
            gone(i);
            return;
        }
        if (o_life[i] == -2) {
            o_vy[i] = -o_vy[i];
            int8_t vx = (int8_t)(steps & 7) - 4;
            if (wall(i, vx))
                vx = -vx;
            o_vx[i] = vx * ONE;
            o_life[i] = BIRD_LIFE;
        } else if (--o_life[i] <= 0) {
            o_orient[i] = !o_orient[i];
            o_life[i] = BIRD_LIFE;
        }
        move(i);
        o_sym[i] = SYM_BIRD + o_orient[i];
        if (o_y[i] <= ground[o_x[i]] || o_y[i] >= MAX_Y) {
            o_y[i] -= DY(i);
            o_life[i] = -2;
        }
    }
}

/* ---------------------------------------------------------------- collisions */

static void crater(uint8_t i)
{
    static const uint8_t depth[8] = {1, 2, 2, 3, 3, 2, 2, 1};
    int16_t x = o_x[i] + (sym_w[o_sym[i]] - 8) / 2;
    if (x > WORLD - 8)
        x = WORLD - 8;
    for (uint8_t k = 0; k < 8; k++) {
        uint8_t least = ground0[x + k] < 40 ? 20 : ground0[x + k] - 20;
        uint8_t g = ground[x + k] - depth[k];
        if (g < least)
            g = least;
        if (g < ground[x + k])
            ground[x + k] = g;
    }
    gfx_dug(x, 8);
}

static void crash_plane(uint8_t i)
{
    o_angle[i] = (o_angle[i] + (DX(i) < 0 ? 2 : -2)) & 15;
    o_state[i] = CRASHED;
    p_at_home[i] = false;
    o_vx[i] = o_vy[i] = 0;
    p_speed[i] = 0;
    o_hit[i] = away(planes0[i].x, o_x[i]) < SAFE_RESET && away(p_home_y[i], o_y[i]) < SAFE_RESET ? CRASH_COUNT * 2 : CRASH_COUNT;
}

/* Midair: what's left of two planes flies apart */
static uint8_t bounced;
static uint8_t bounce_who[PLANES];
static int16_t bounce_x[PLANES], bounce_y[PLANES];
static int8_t push_x, push_y;

/* A penalty for the one who shot it, or flew into it */
static bool penalty(uint8_t by, int16_t n)
{
    if (by == NONE)
        return false;
    uint8_t t = o_type[by];
    if (t == T_SHOT || t == T_BOMB || (t == T_PLANE && (o_state[by] == FLYING || (o_state[by] == FALLING && o_hit[by] == FALL_COUNT)) && !p_at_home[by])) {
        if (t != T_SHOT || !o_owner[by]) /* what the enemy shoots isn't our fault */
            points(o_side[by], n);
        return true;
    }
    return false;
}

/* i is hit by by; or by the ground, NONE */
static void kill(uint8_t i, uint8_t by)
{
    uint8_t bt = by == NONE ? T_NONE : o_type[by];
    if ((bt == T_BIRD || bt == T_FLOCK) && o_type[i] != T_PLANE)
        return;
    switch (o_type[i]) {
    case T_BOMB:
        if (o_life[i] >= 0)
            explode(i, false);
        o_life[i] = -1;
        if (by == NONE)
            crater(i);
        sfx_stop(LANE_FALL);
        return;
    case T_SHOT:
        if (!(bt == T_PLANE && o_life[i] >= SHOT_LIFE - 1))
            o_life[i] = 1;
        return;
    case T_DEBRIS:
        if (by == NONE)
            o_life[i] = 1;
        return;
    case T_TARGET:
        if (o_state[i] != STANDING || bt == T_DEBRIS)
            return;
        if (bt == T_SHOT) {
            o_hit[i] += TARGET_HIT;
            if (o_hit[i] <= TARGET_HIT * ((level > 10 ? 10 : level) + 1)) {
                noise(SFX_CLANG, SFX_PRI_LOW, o_x[i]);
                return;
            }
        }
        o_state[i] = FINISHED;
        explode(i, false);
        o_sym[i] = SYM_WRECK;
        points(o_side[i], o_orient[i] == OIL ? 200 : 100);
        if (o_side[i]) {
            if (!--targets_left)
                end_game(true);
        } else {
            ours_left--;
        }
        return;
    case T_PLANE:
        if ((bt == T_SHOT && o_life[by] >= SHOT_LIFE - 1) || o_state[i] == CRASHED || (p_ending[i] == WINNER && !i) || (bt == T_BIRD && p_at_home[i]))
            return;
        if (by == NONE) {
            if (o_state[i] != FALLING)
                points(o_side[i], 50);
            explode(i, true);
            crater(i);
            crash_plane(i);
            if (!i) {
                engine_stop();
                sfx_stop(LANE_FALL);
            }
            return;
        }
        if (o_state[i] == FINISHED)
            return;
        if (!i && mode != DEMO) {
            if (bt == T_SHOT)
                gfx_splash(0);
            else if (bt == T_BIRD || bt == T_FLOCK)
                gfx_splash(1);
            else if (bt == T_OX && o_state[i] != FALLING) /* once, not for as long as it slides */
                gfx_splash(2);
        }
        if (o_state[i] == FALLING)
            return;
        if (bt == T_SHOT || bt == T_BIRD || bt == T_OX || bt == T_FLOCK) {
            noise(SFX_HIT, SFX_PRI_EVENT, o_x[i]);
        } else {
            explode(i, true);
            if (bt == T_PLANE) {
                push_x = -push_x;
                push_y = -push_y;
                bounce_who[bounced] = i;
                bounce_x[bounced] = (((DX(i) + DX(by)) >> 1) + push_x) * ONE;
                bounce_y[bounced++] = (((DY(i) + DY(by)) >> 1) + push_y) * ONE;
            }
        }
        hit_plane(i);
        if (!i)
            sfx_play(SFX_DIVE, SFX_PRI_HIT);
        points(o_side[i], 50);
        return;
    case T_BIRD:
        if (penalty(by, 25)) {
            o_life[i] = -1;
            gfx_blast(PIC_SPLAT, o_x[i] + 2, o_y[i]);
            noise(SFX_SQUAWK, SFX_PRI_HIT, o_x[i]);
        } else {
            o_life[i] = -2;
        }
        return;
    case T_FLOCK:
        if (o_life[i] != -1) {
            for (uint8_t k = 0; k < 8; k++)
                bird(i, k);
            o_life[i] = -1;
            noise(SFX_SQUAWK, SFX_PRI_HIT, o_x[i]);
        }
        return;
    case T_OX:
        if (o_state[i] != STANDING || bt == T_DEBRIS)
            return;
        penalty(by, 200);
        o_state[i] = FINISHED;
        o_sym[i] = SYM_OX + 1;
        noise(SFX_MOO, SFX_PRI_EVENT, o_x[i]);
    }
}

#define KILLS 48
static uint8_t killed[KILLS], killer[KILLS], kills;
static uint8_t order[NOBJ], ordered; /* from left to right */

static NOINLINE void sort(void)
{
    static bool in[NOBJ];
    uint8_t n = 0;
    memset(in, 0, sizeof(in));
    for (uint8_t k = 0; k < ordered; k++) {
        uint8_t i = order[k];
        if (o_type[i] == T_NONE || o_type[i] == T_SMOKE || in[i])
            continue;
        in[i] = true;
        order[n++] = i;
    }
    for (uint8_t i = 0; i < obj_end; i++)
        if (!in[i] && o_type[i] != T_NONE && o_type[i] != T_SMOKE)
            order[n++] = i;
    ordered = n;
    for (uint8_t k = 1; k < n; k++) {
        uint8_t i = order[k], j = k;
        int16_t x = o_x[i];
        while (j && o_x[order[(uint8_t)(j - 1)]] > x) {
            order[j] = order[(uint8_t)(j - 1)];
            j--;
        }
        order[j] = i;
    }
}

static void on_ground(uint8_t i)
{
    uint8_t w = sym_w[o_sym[i]], h = sym_h[o_sym[i]];
    const uint8_t *g = &ground[o_x[i]];
    for (uint8_t x = 0; x < w; x++) {
        int16_t y = o_y[i] - g[x];
        if (y < h && (y < 0 || solid(o_sym[i], x, y))) {
            if (kills < KILLS) {
                killed[kills] = i;
                killer[kills++] = NONE;
            }
            return;
        }
    }
}

static void collide(void)
{
    kills = bounced = 0;
    push_x = steps & 1 ? -2 : 2;
    push_y = steps & 1 ? -1 : 1;
    sort();
    for (uint8_t k = 0; k < ordered; k++) {
        uint8_t i = order[k], t = o_type[i], w = sym_w[o_sym[i]];
        for (uint8_t j = k + 1; j < ordered; j++) {
            uint8_t b = order[j];
            if (o_x[b] - o_x[i] >= w)
                break;
            /* what stands on the ground doesn't hit its like */
            if (b < O_FREE && b >= O_TARGET && i < O_FREE && i >= O_TARGET)
                continue;
            if (touching(i, b) && kills < KILLS - 1) {
                killed[kills] = i;
                killer[kills++] = b;
                killed[kills] = b;
                killer[kills++] = i;
            }
        }
        if (t == T_PLANE ? o_state[i] != FINISHED && o_y[i] < ground[o_x[i] + 8] + 24 : t == T_BOMB && o_y[i] < ground[o_x[i] + 4] + 12)
            on_ground(i);
    }
    for (uint8_t k = 0; k < kills; k++)
        kill(killed[k], killer[k]);
    for (uint8_t k = 0; k < bounced; k++) {
        o_vx[bounce_who[k]] = bounce_x[k];
        o_vy[bounce_who[k]] = bounce_y[k];
    }
}

/* ---------------------------------------------------------------- */

void sim_step(uint8_t keys)
{
    for (uint8_t i = 0; i < PLANES; i++) {
        p_was_angle[i] = o_angle[i];
        p_was_orient[i] = o_orient[i];
    }
    for (uint8_t i = 0; i < obj_end; i++) {
        o_px[i] = o_x[i];
        o_py[i] = o_y[i];
    }
    if (mode == DEMO)
        their_plane(0);
    else
        our_plane(keys);
    for (uint8_t i = 1; i < PLANES; i++)
        their_plane(i);
    for (uint8_t i = O_TARGET; i < O_OX; i++)
        move_target(i);
    for (uint8_t i = O_FREE; i < obj_end; i++)
        if (o_type[i])
            move_other(i);
    while (obj_end > O_FREE && !o_type[obj_end - 1])
        obj_end--;
    steps++;
    collide();
}

void sim_start(uint8_t m, uint8_t l)
{
    mode = m;
    level = l;
    min_speed = MIN_SPEED + l;
    max_speed = MAX_SPEED + l;
    target_range = 150;
    if (l < 6)
        target_range -= 15 * (6 - l);
    target_range = square(target_range);
    ending = end_count = crashes = targets_left = ours_left = 0;
    level_over = false;
    steps = 0;
    ordered = 0;
    obj_end = O_FREE;
    memset(o_type, 0, sizeof(o_type));
    memset(o_hit, 0, sizeof(o_hit));
    memset(p_ending, 0, sizeof(p_ending));
    memcpy(ground, ground0, WORLD);

    for (uint8_t k = 0; k < PLANES; k++)
        plane_home(k, true);
    for (uint8_t k = 0; k < TARGETS; k++) {
        const target0_t *t = &targets0[k];
        uint8_t i = O_TARGET + k, low = 255, high = 0;
        for (uint8_t x = 0; x < 16; x++) {
            uint8_t g = ground[t->x + x];
            low = g < low ? g : low;
            high = g > high ? g : high;
        }
        uint8_t g = (uint8_t)(((uint16_t)low + high) / 2);
        memset(&ground[t->x], g, 16);
        o_type[i] = T_TARGET;
        o_state[i] = STANDING;
        o_orient[i] = t->kind;
        o_side[i] = t->side;
        o_vx[i] = o_vy[i] = 0;
        o_lx[i] = o_ly[i] = 0;
        o_sym[i] = SYM_TARGET + t->kind + t->mirror;
        place(i, (int16_t)t->x, g + 16);
        if (t->side)
            targets_left++;
        else
            ours_left++;
    }
    for (uint8_t k = 0; k < OXEN; k++) {
        uint8_t i = O_OX + k;
        o_type[i] = T_OX;
        o_state[i] = m == NOVICE ? FINISHED : STANDING;
        o_side[i] = NONE;
        o_sym[i] = SYM_OX;
        place(i, (int16_t)oxen0[k], ground[oxen0[k]] + 16);
        if (m == NOVICE)
            o_type[i] = T_NONE;
    }
    for (uint8_t k = 0; k < FLOCKS && m != NOVICE; k++) {
        uint8_t i = new_object(T_FLOCK);
        place(i, (int16_t)flocks0[k], MAX_Y - 1);
        o_vx[i] = flocks0[k] < WORLD / 2 ? 2 * ONE : -2 * ONE;
        o_life[i] = FLOCK_LIFE;
        o_sym[i] = SYM_FLOCK;
        bird(i, 1);
    }
}
