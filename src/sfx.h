#ifndef SFX_H
#define SFX_H

#include <stdbool.h>
#include <stdint.h>
#include "gen/sfx_ids.h"

/* Priorities within a lane (gen/sfx_ids.h), and among the samples: a lower one never cuts
 * off a higher one. */
#define SFX_PRI_LOW   1
#define SFX_PRI_HIT   3
#define SFX_PRI_EVENT 4
#define SFX_PRI_TOP   5

extern bool sfx_quiet; /* the title's war makes no sound */
void sfx_init(void);
void sfx_stop_pcm(void); /* before a long load, or it starves */
void sfx_stop(uint8_t lane);
void sfx_play(uint8_t id, uint8_t priority);
void sfx_update(void);

#endif /* SFX_H */
