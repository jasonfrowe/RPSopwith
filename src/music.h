#ifndef MUSIC_H
#define MUSIC_H

#include <stdbool.h>
#include <stdint.h>

enum { SONG_BOGEY, SONG_ARMENTIERES, SONG_GARRYOWEN, SONG_TITLE, SONG_WIN, SONG_OVER, SONG_NONE = 255 }; /* the first three in turn, level by level */

extern bool music_on;
void music_init(void);
void music_play(uint8_t song); /* nothing, if it's playing already */
void music_play_once(uint8_t song);
void music_stop(void);
void music_pause(bool on);
void music_update(uint8_t frames);

#endif
