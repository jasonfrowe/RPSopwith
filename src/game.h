#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>
#include "gen/assets.h"

#define NOINLINE __attribute__((noinline))

/* ---------------------------------------------------------------- sim.c: the war, 10 steps a second, by the original's rules */

#define MAX_Y 200       /* the sky ends here. y counts up; an object's is its top line */
#define ANGLES 16       /* 0 to the right, 4 up */
#define MAX_THROTTLE 4
#define MAX_FUEL 9000
#define MAX_ROUNDS 200
#define MAX_BOMBS 5
#define MAX_CRASH 5     /* lives */
#define NONE 0xFF

enum { T_NONE, T_PLANE, T_TARGET, T_OX, T_FLOCK, T_BIRD, T_SHOT, T_BOMB, T_DEBRIS, T_SMOKE };
enum { FLYING, STALLED, FALLING, CRASHED, FINISHED, STANDING };
enum { NOVICE, EXPERT, COMPUTER, DEMO }; /* mode */
enum { PLAYING, WINNER, LOSER };         /* ending */
enum { K_PULL = 1, K_PUSH = 2, K_FASTER = 4, K_SLOWER = 8, K_FLIP = 16, K_FIRE = 32, K_BOMB = 64, K_HOME = 128 };

/* Objects: planes first (0 is ours), then what stands on the ground, then whatever comes and goes */
#define NOBJ 100
#define O_TARGET PLANES
#define O_OX (O_TARGET + TARGETS)
#define O_FREE (O_OX + OXEN)
extern uint8_t o_type[NOBJ], o_state[NOBJ], o_angle[NOBJ], o_orient[NOBJ], o_sym[NOBJ], o_side[NOBJ], o_owner[NOBJ];
extern int8_t o_life[NOBJ], o_hit[NOBJ];
extern int16_t o_x[NOBJ], o_y[NOBJ], o_vx[NOBJ], o_vy[NOBJ]; /* where, and 256ths of a line a step */
extern int16_t o_px[NOBJ], o_py[NOBJ];                       /* a step ago */
extern uint8_t obj_end;                                      /* there are none from here on */

extern int16_t p_fuel[PLANES];
extern uint8_t p_rounds, p_bombs, p_speed[PLANES], p_accel[PLANES], p_at_home[PLANES], p_going_home;
extern uint8_t p_was_angle[PLANES], p_was_orient[PLANES], p_firing[PLANES];

extern uint8_t ground[WORLD];
extern uint8_t mode, level, ending, end_count, crashes, targets_left;
extern int32_t score;
extern bool level_over; /* the end's been shown */
extern uint16_t steps;

void sim_start(uint8_t mode, uint8_t level); /* the score stays */
void sim_step(uint8_t keys);
uint8_t rnd(void);

/* ---------------------------------------------------------------- gfx.c */

enum { G_TOP_L = 1, G_TOP, G_TOP_R, G_LEFT, G_RIGHT, G_END_L, G_END, G_END_R }; /* the font's own, as in tools/lettering.py */

extern bool old;        /* the look of 1984 */
extern int16_t cam;
extern uint16_t late;   /* pictures that weren't ready in a frame */

void gfx_init(void);
void gfx_look(void);    /* loads the pictures of the look */
void gfx_light(void);   /* and the light of the level */
void gfx_reset(void);   /* the ground anew */
void gfx_logo(bool on);
void gfx_show(void);    /* just after vsync: the only place that changes the picture */
void gfx_build(uint8_t phase); /* the next one, 0 to 5 of a step */
void gfx_dug(int16_t x, uint8_t n); /* the ground has changed */
void gfx_blast(uint8_t pic, int16_t x, int16_t y);
void gfx_splash(uint8_t kind);
void gfx_clear_fx(void);
void text(uint8_t col, uint8_t row, uint8_t colour, const char *s); /* colour: C_, and 16 times the one behind it */
void text_centre(uint8_t row, uint8_t colour, const char *s);
void text_clear(uint8_t row, uint8_t rows);
void text_panel(uint8_t col, uint8_t row, uint8_t w, uint8_t h); /* and the rows above and below, for its edge */
void text_big(uint8_t col, uint8_t row, uint8_t glyph, uint8_t w); /* the last two: a BIG_ */
void text_big_digit(uint8_t col, uint8_t row, uint8_t n);
void text_strip(uint8_t row, const char *s);
char *number(int32_t n); /* right-aligned in 6 */

/* ---------------------------------------------------------------- hud.c */

void hud_reset(void);
void hud_update(void);  /* a little each frame */

#endif
