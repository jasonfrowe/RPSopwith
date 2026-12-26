/*
 * Our engine, and the nearest enemy's from the side it's on. It's a rotary: a soft pulse for each firing, one at half the rate that makes it
 * throb, and noise that's open only for a moment at each. The notes are held, and a held note's level is its decay level, so only
 * that, the pitch, the duty and the pan change.
 */
#include <rp6502.h>
#include "engine.h"
#include "game.h"
#include "xram.h"

#define CH(n, field) (XRAM_PSG + (n) * sizeof(psg_channel_t) + offsetof(psg_channel_t, field))
#define SILENT 15
#define LOUDEST 8 /* a note is only held at levels no louder than its attack's: never make that SILENT */
enum { FIRE, THROB, RASP, THEIRS };

static uint16_t revs;    /* in the PSG's freq */
static bool running;

static void level_of(uint8_t n, uint8_t l)
{
    xram0_poke8(CH(n, decay), (uint8_t)(l << 4));
}

void engine_start(void)
{
    static const uint8_t wave[4] = {PSG_WAVE_SINE, PSG_WAVE_SINE, PSG_WAVE_NOISE, PSG_WAVE_SINE};
    if (running)
        return;
    revs = PSG_FREQ_HZ(30);
    for (uint8_t i = 0; i < 4; i++) {
        psg_channel_t c = {revs, 74, LOUDEST << 4, SILENT << 4, wave[i] | 4, PSG_PAN(0) | PSG_GATE, 0};
        xram0_write(XRAM_PSG + i * sizeof(c), &c, sizeof(c));
    }
    running = true;
}

void engine_stop(void)
{
    running = false;
    for (uint8_t n = 0; n < 4; n++)
        xram0_poke8(CH(n, pan_gate), 0);
}

void engine_update(void)
{
    if (!running)
        return;
    uint8_t state = o_state[0], speed = p_speed[0], gas = p_accel[0];
    uint16_t want = PSG_FREQ_HZ(34) + speed * PSG_FREQ_HZ(5) + gas * PSG_FREQ_HZ(6);
    bool dead = state == FALLING || state == STALLED || p_fuel[0] <= 0;
    if (dead)
        want = PSG_FREQ_HZ(28);         /* it coughs */
    if (want > revs)
        revs += ((want - revs) >> 4) + 1;
    else
        revs -= (revs - want) >> 4;
    uint16_t f = revs + (rnd() & (dead ? 31 : 3));
    bool pull = gas > 1 && !dead;
    xram0_poke16(CH(FIRE, freq), f);
    xram0_poke8(CH(FIRE, duty), pull ? 46 : 74); /* narrower is harder */
    level_of(FIRE, dead ? 13 : pull ? 11 : 12);
    xram0_poke16(CH(THROB, freq), (f >> 1) + 4);
    level_of(THROB, dead ? SILENT : 13);
    xram0_poke16(CH(RASP, freq), f);
    xram0_poke8(CH(RASP, duty), pull ? 76 : 44);
    level_of(RASP, pull ? 12 : 13);

    uint8_t near = NONE;
    int16_t best = 300, d = 0;
    for (uint8_t i = 1; i < PLANES; i++) {
        if (o_state[i] > STALLED || !p_speed[i])
            continue;
        int16_t dx = o_x[i] - o_x[0], a = dx < 0 ? -dx : dx;
        if (a < best) {
            best = a;
            d = dx;
            near = i;
        }
    }
    if (near == NONE) {
        level_of(THEIRS, SILENT);
        return;
    }
    int8_t closing = (int8_t)(o_vx[near] >> 8) - (int8_t)(o_vx[0] >> 8);
    if (d > 0)
        closing = -closing;
    xram0_poke16(CH(THEIRS, freq), PSG_FREQ_HZ(88) + p_speed[near] * PSG_FREQ_HZ(5) + (int16_t)closing * 5);
    d /= 5;
    xram0_poke8(CH(THEIRS, pan_gate), PSG_PAN((int8_t)(d > 55 ? 55 : d < -55 ? -55 : d)) | PSG_GATE);
    level_of(THEIRS, best < 90 ? 12 : best < 180 ? 13 : 14);
}
