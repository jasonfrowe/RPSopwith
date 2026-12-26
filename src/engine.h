#ifndef ENGINE_H
#define ENGINE_H

#include <stdint.h>

void engine_start(void);
void engine_stop(void);         /* until engine_start() */
void engine_update(void);       /* once a frame */

#endif
