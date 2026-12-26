#define SFX_TABLES /* of gen/sfx_ids.h, which xram.h brings in */
#include <fcntl.h>
#include <rp6502.h>
#include <stdbool.h>
#include <unistd.h>
#include "xram.h"

#include "sfx.h"

/*
 * From 6502 Driver. Most effects play on the PSG, from streams of steps in XRAM. Its channels
 * 4-7 are lanes (gen/sfx_ids.h): one voice for guns, one for what falls, two for chimes. Each has
 * its own priority, so none cuts off another's. Channels 0-3 are the engines' (engine.c).
 *
 * What the PSG can't do is samples, on the PCM device: one at a time, streamed
 * from ROM:pcm.bin through a buffer in XRAM. The music has all of the OPL2.
 */

/* What a channel does for some frames, as tools/gen_sfx.py writes it. */
typedef struct
{
    uint8_t frames; /* 0 ends the stream; with RESTART, a new note */
    int16_t slide;  /* added to freq each frame */
    uint16_t freq;  /* from here on, a psg_channel_t up to its gate */
    uint8_t duty, attack, decay, release_wave, pan_gate;
} step_t;
_Static_assert(sizeof(step_t) == 10, "step_t must match gen_sfx.py's stream()");
#define RESTART 0x80

/* As in vgm.c: stdio.h is a lot to bring in for this. */
#ifndef SEEK_SET
#define SEEK_SET 0
#endif

#define VOICES 4
static const uint8_t lane_first[LANE_COUNT + 1] = LANE_VOICES;
static uint16_t v_next[VOICES]; /* the next step, in XRAM */
static uint16_t v_freq[VOICES];
static int16_t v_slide[VOICES];
static uint8_t v_frames[VOICES]; /* left of this step; 0 when idle */
static uint8_t lane_priority[LANE_COUNT];

/* What sfx_play() asked for this frame, by lane, the samples' last. */
static uint8_t want[LANE_COUNT + 1], want_priority[LANE_COUNT + 1];

#define FIRST 4 /* the engines have the channels before */
#define CHANNEL(v) (XRAM_PSG + (uint8_t)(((v) + FIRST) * sizeof(psg_channel_t)))

bool sfx_quiet;

static __attribute__((noinline)) void let_go(uint8_t v)
{
    xram0_poke8(CHANNEL(v) + offsetof(psg_channel_t, pan_gate), 0);
}

/* The next step of voice v; at the end its note is let go. */
static __attribute__((noinline)) void step(uint8_t v)
{
    static step_t s;
    xram0_read(&s, v_next[v], sizeof(s));
    v_next[v] += sizeof(s);
    v_frames[v] = s.frames & (uint8_t)~RESTART;
    if (!v_frames[v] || (s.frames & RESTART))
        let_go(v);
    if (!v_frames[v])
        return;
    v_freq[v] = s.freq;
    v_slide[v] = s.slide;
    xram0_write(CHANNEL(v), &s.freq, offsetof(psg_channel_t, pan_gate) + 1);
}

/* ---- samples ---- */

#define PCM_N (SFX_COUNT - SFX_PCM)
#define FRAME 368  /* bytes played in one */

static int pcm_dev = -1, pcm_rom = -1;
static uint16_t pcm_len[PCM_N];
static long pcm_start[PCM_N];
static uint16_t pcm_left;           /* of the sample, still in the ROM */
static uint16_t pcm_at, pcm_filled; /* the part of the buffer yet to go */
static uint16_t pcm_queued;         /* about how much the device holds */
static uint8_t pcm_priority;        /* 0 when idle */

static void pcm_init(void)
{
    pcm_rom = open("ROM:pcm.bin", O_RDONLY);
    if (pcm_rom >= 0)
        read(pcm_rom, pcm_len, sizeof(pcm_len));
    long at = sizeof(pcm_len);
    for (uint8_t i = 0; i < PCM_N; i++) {
        pcm_start[i] = at;
        at += pcm_len[i];
    }
    pcm_dev = open("PCM:22050,8,1", O_WRONLY);
}

/* From the start of a sample; what the device has already is played first */
static void pcm_from(uint8_t id)
{
    pcm_filled = 0;
    pcm_left = pcm_len[id - SFX_PCM];
    lseek(pcm_rom, pcm_start[id - SFX_PCM], SEEK_SET);
}

/* A frame plays 368 bytes, and the device holds 4096: this keeps it ahead. */
static void pcm_feed(void)
{
    if (!pcm_filled) {
        if (!pcm_left) {
            pcm_priority = 0;
            return;
        }
        int got = read_xram(XRAM_PCM, pcm_left < PCM_BUFFER ? pcm_left : PCM_BUFFER, pcm_rom);
        if (got <= 0) {
            pcm_left = pcm_priority = 0;
            return;
        }
        pcm_left -= (uint16_t)got;
        pcm_filled = (uint16_t)got;
        pcm_at = XRAM_PCM;
    }
    int put = write_xram(pcm_at, pcm_filled, pcm_dev);
    if (put > 0) {
        pcm_at += (uint16_t)put;
        pcm_filled -= (uint16_t)put;
        pcm_queued += (uint16_t)put;
    }
}

void sfx_stop_pcm(void)
{
    if (!pcm_priority && !pcm_queued)
        return;
    pcm_left = pcm_filled = pcm_queued = pcm_priority = 0;
    lseek(pcm_dev, 0, SEEK_SET); /* empties it */
}

static void pcm_play(uint8_t id, uint8_t priority)
{
    if (priority < pcm_priority || pcm_dev < 0 || pcm_rom < 0)
        return;
    sfx_stop_pcm();
    pcm_from(id);
    pcm_priority = priority;
    pcm_feed();
}

void sfx_stop(uint8_t lane)
{
    for (uint8_t v = lane_first[lane]; v < lane_first[lane + 1]; v++) {
        v_frames[v] = 0;
        let_go(v);
    }
    lane_priority[lane] = want_priority[lane] = 0;
}

/* ---- */

void sfx_init(void)
{
    xram0_set(XRAM_PSG, 0, sizeof(psg_t));
    xreg_ria_psg(XRAM_PSG);
    pcm_init();
}

/* Only notes it for sfx_update(), so that it costs its many callers little. */
void sfx_play(uint8_t id, uint8_t priority)
{
    if (sfx_quiet)
        return;
    uint8_t lane = id >= SFX_PCM ? LANE_COUNT : sfx_table[id].lane;
    if (priority > want_priority[lane]) {
        want_priority[lane] = priority;
        want[lane] = id;
    }
}

static void start(uint8_t lane)
{
    uint8_t id = want[lane], priority = want_priority[lane];
    want_priority[lane] = 0;
    if (priority < lane_priority[lane])
        return;
    lane_priority[lane] = priority;
    for (uint8_t i = 0, v = lane_first[lane]; v < lane_first[lane + 1]; i++, v++) {
        uint16_t at = sfx_table[id].voice[i];
        v_frames[v] = 0;
        if (at == SFX_NO_VOICE) {
            let_go(v);
        } else {
            v_next[v] = XRAM_SFX_DATA + at;
            step(v);
        }
    }
}

void sfx_update(void)
{
    for (uint8_t v = 0; v < VOICES; v++) {
        if (!v_frames[v])
            continue;
        if (--v_frames[v] == 0) {
            step(v);
        } else if (v_slide[v]) {
            v_freq[v] += (uint16_t)v_slide[v];
            xram0_poke16(CHANNEL(v), v_freq[v]);
        }
    }
    for (uint8_t lane = 0; lane < LANE_COUNT; lane++)
        if (!v_frames[lane_first[lane]] && !v_frames[lane_first[lane + 1] - 1])
            lane_priority[lane] = 0;

    pcm_queued = pcm_queued > FRAME ? pcm_queued - FRAME : 0;
    if (want_priority[LANE_COUNT]) {
        pcm_play(want[LANE_COUNT], want_priority[LANE_COUNT]);
        want_priority[LANE_COUNT] = 0;
    } else if (pcm_priority) {
        pcm_feed();
    }
    for (uint8_t lane = 0; lane < LANE_COUNT; lane++)
        if (want_priority[lane])
            start(lane);
}
