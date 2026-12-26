/* The music: OPL2 writes, by the frame, streamed from the ROM. tools/mkopl.py packs them, from VGMs. */
#include <fcntl.h>
#include <rp6502.h>
#include <unistd.h>
#include "music.h"
#include "opl.h"
#include "xram.h"

#ifndef SEEK_SET
#define SEEK_SET 0
#endif

#define HALF (SONG_BUFFER / 2)
#define CATCH_UP 8 /* frames of a tune played at once, at most, after a slow one */

bool music_on = true;
static int fd = -1;
static uint8_t current = SONG_NONE;
static bool once, paused;
static uint32_t loop_at;
static uint16_t at, have; /* in the buffer: the next byte, and how many there are */
static bool half;         /* the half that's filled next */
static uint8_t wait;      /* frames to the next writes */

static void quiet(void)
{
    for (uint8_t ch = 0; ch < 9; ch++)
        opl_write((uint8_t)(0xB0 + ch), 0);
}

static void fill(void)
{
    while (have <= HALF) {
        int got = read_xram(XRAM_SONG + (half ? HALF : 0), HALF, fd);
        if (got <= 0)
            return;
        have += (uint16_t)got;
        half = !half;
    }
}

static uint8_t byte(void)
{
    uint8_t b = xram0_peek8(XRAM_SONG + at);
    at = (at + 1) & (SONG_BUFFER - 1);
    have--;
    return b;
}

static void start(uint32_t offset)
{
    lseek(fd, (long)offset, SEEK_SET);
    at = have = 0;
    half = false;
    fill();
    wait = byte();
}

void music_init(void)
{
    xram0_set(XRAM_OPL, 0, sizeof(opl_t));
    xreg_ria_opl(XRAM_OPL);
    opl_init();
}

void music_stop(void)
{
    if (fd >= 0)
        close(fd);
    fd = -1;
    current = SONG_NONE;
    quiet();
}

void music_play(uint8_t song)
{
    static const char *const files[] = {"ROM:Bogey.opl", "ROM:Armentieres.opl", "ROM:Garryowen.opl", "ROM:Title.opl", "ROM:Win.opl", "ROM:Over.opl"};
    paused = false;
    if (song == current && music_on)
        return;
    music_stop();
    once = false;
    if (!music_on)
        return;
    fd = open(files[song], O_RDONLY);
    if (fd < 0)
        return;
    current = song;
    read(fd, &loop_at, sizeof(loop_at));
    start(4);
}

void music_play_once(uint8_t song)
{
    music_play(song);
    once = true;
}

void music_pause(bool on)
{
    paused = on;
    if (on)
        quiet();
}

/* One frame's writes. The registers are the first page of XRAM */
static void writes(void)
{
    uint8_t n = byte();
    have -= (uint16_t)n * 2;
    RIA.step0 = 1;
    volatile uint8_t *reg = (volatile uint8_t *)&RIA.addr1;
    RIA.addr1 = XRAM_OPL;
    while (n) {
        uint16_t run = (SONG_BUFFER - at) / 2;
        uint8_t k = n < run ? n : (uint8_t)run;
        RIA.addr0 = XRAM_SONG + at;
        at = (at + (uint16_t)k * 2) & (SONG_BUFFER - 1);
        n -= k;
        do {
            *reg = RIA.rw0;
            RIA.rw1 = RIA.rw0;
            RIA.addr1 = XRAM_OPL;
        } while (--k);
    }
}

void music_update(uint8_t frames)
{
    if (fd < 0 || paused)
        return;
    if (frames > CATCH_UP)
        frames = CATCH_UP;
    while (frames--) {
        if (--wait)
            continue;
        writes();
        fill();
        wait = byte();
        if (!wait) {
            if (once) {
                music_stop();
                return;
            }
            start(loop_at);
        }
    }
}
