#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stdint.h>

/* For the menus: pressed in this frame and not the last */
enum { IN_UP = 1, IN_DOWN = 2, IN_LEFT = 4, IN_RIGHT = 8, IN_GO = 16, IN_BACK = 32, IN_START = 64, IN_LOOK = 128 };

extern bool arcade;             /* the stick or an arrow up climbs; otherwise it's a control column: back climbs */
extern bool pad_on;             /* there's a gamepad */

void input_init(void);
void input_update(void);        /* once a frame */
bool pressed(uint8_t what);
uint8_t input_fly(void);        /* K_, for a step: what's held, and what was tapped since the last */
void input_forget(void);

#endif
