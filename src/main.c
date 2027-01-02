/*
 * Sopwith, for the Picocomputer 6502. The war goes on in sim.c, 10 steps a second, as it did in 1984; here are the menus around it, and the
 * loop, which shows 60 pictures a second.
 */
#include <rp6502.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"
#include "game.h"
#include "input.h"
#include "music.h"
#include "save.h"
#include "sfx.h"

enum { ST_TITLE, ST_FLY, ST_PAUSE, ST_BONUS, ST_ENTRY };
uint8_t state;
uint16_t clock_;                /* frames in this state */
volatile uint8_t debug_level;   /* the tests poke this: the level a game starts at */
uint16_t pictures;
uint8_t took[4];                /* how many frames the pictures took */
uint32_t sim_hash;              /* of all the steps so far, for the tests */

static uint8_t phase;           /* frames into the step */
static uint8_t choice, page;
static uint16_t message_left;
static uint8_t rank, letter;

/* ---------------------------------------------------------------- messages, over the flying */

#define MESSAGE_ROW 4 /* and the rows around it, for the plate */

static const char *message_text;    /* 0 when it's a heading that's shown */
static uint8_t message_colour, message_w, message_open;

static void message_clear(void)
{
    text_clear(MESSAGE_ROW - 1, 4);
}

/* It opens from the middle, in message_step() */
static void message(uint8_t colour, const char *s, uint16_t frames)
{
    message_clear();
    message_text = s;
    message_colour = colour;
    message_w = ((uint8_t)strlen(s) + 5) & ~1;
    message_open = 2;
    message_left = frames;
}

static void heading(uint8_t glyph, uint8_t w, uint8_t number, uint16_t frames)
{
    message_clear();
    uint8_t digits = !number ? 0 : number > 9 ? 3 : 2, all = w + digits, col = (40 - all) / 2;
    text_panel(col - 2, MESSAGE_ROW, all + 4, 2);
    text_big(col, MESSAGE_ROW, glyph, w);
    if (number > 9)
        text_big_digit(col + w + 1, MESSAGE_ROW, number / 10);
    if (number)
        text_big_digit(col + all - 1, MESSAGE_ROW, number % 10);
    message_open = message_w = 0;
    message_left = frames;
}

static void message_step(uint8_t n)
{
    if (!message_left)
        return;
    if (message_open < message_w) {
        message_open = message_open + 6 > message_w ? message_w : message_open + 6;
        text_panel((40 - message_open) / 2, MESSAGE_ROW, message_open, 1);
        if (message_open == message_w)
            text_centre(MESSAGE_ROW, C_PANEL << 4 | message_colour, message_text);
    }
    message_left = message_left > n ? message_left - n : 0;
    if (!message_left)
        message_clear();
}

static void enter(uint8_t s)
{
    state = s;
    clock_ = 0;
    text_clear(0, 26);
    message_left = 0;
    input_forget();
}

/* ---------------------------------------------------------------- the title */

enum { M_NOVICE, M_EXPERT, M_COMPUTER, M_LOOK, M_STICK, M_MUSIC, M_QUIT, MENU };

/* QUIT is there only if a launcher started us: without one, exit() stops a MiSTer, a Pocket, RetroArch or a web page for good */
static bool launched;

#define TITLE_ROW 14 /* low, so that the war's to be seen */

/* In the pause the lines are these: its first is RESUME, and its last goes to the title */
#define M_RESUME M_COMPUTER

static const char *option(uint8_t k)
{
    if (state == ST_PAUSE && k == M_RESUME)
        return "RESUME";
    if (state == ST_PAUSE && k == M_QUIT)
        return "TITLE SCREEN";
    static const char *const names[MENU] = {"NOVICE", "EXPERT", "VS COMPUTER", 0, 0, 0, "QUIT"};
    switch (k) {
    case M_LOOK:
        return old ? "GRAPHICS     1984" : "GRAPHICS      NEW";
    case M_STICK:
        return arcade ? "STICK UP   CLIMBS" : "STICK UP    DIVES";
    case M_MUSIC:
        return music_on ? "MUSIC          ON" : "MUSIC         OFF";
    }
    return names[k];
}

#define MENU_COL 8 /* the menus' plates */
#define MENU_W 24

static uint8_t menu_end(void) { return launched || state == ST_PAUSE ? MENU : M_QUIT; }

static void options(uint8_t from, uint8_t row)
{
    for (uint8_t k = from; k < menu_end(); k++, row++) {
        bool on = k == choice;
        uint8_t colour = on ? C_PICK << 4 | C_GOLD : C_PANEL << 4 | (k >= M_LOOK ? C_GREY : C_WHITE);
        text(MENU_COL + 1, row, colour, on ? " >                    " : "                      ");
        text(MENU_COL + 4, row, colour, option(k));
        if (k == M_COMPUTER)
            row++;
    }
}

static void scores(void)
{
    static const uint8_t board[2] = {BIG_BOARD};
    text_big((40 - board[1]) / 2, TITLE_ROW, board[0], board[1]);
    for (uint8_t i = 0; i < SCORES; i++) {
        uint8_t c = C_PANEL << 4 | (i ? C_WHITE : C_GOLD);
        text(13, TITLE_ROW + 2 + i, c, saved.name[i]);
        text(21, TITLE_ROW + 2 + i, c, number(saved.score[i]));
    }
}

static void title_page(void)
{
    text_panel(MENU_COL, TITLE_ROW, MENU_W, 8);
    if (page == 1)
        scores();
    else
        options(0, TITLE_ROW);
    text_strip(25, "AFTER DAVID L. CLARK'S SOPWITH, 1984");
}

static void look(void)
{
    old = !old;
    gfx_look();
    hud_reset();
    if (state == ST_TITLE)
        gfx_logo(true);
    saved.old = old;
}

static void to_title(void)
{
    engine_stop();
    sfx_quiet = true;
    score = 0;
    sim_start(DEMO, 0);
    gfx_light();
    gfx_reset();
    gfx_logo(true);
    hud_reset();
    enter(ST_TITLE);
    if (choice == M_QUIT)       /* the pause's last line, too */
        choice = M_NOVICE;
    page = 0;
    phase = 0;
    title_page();
    music_play(SONG_TITLE);
}

/* An option with left, right or fire; whether it was one */
static bool turn_option(uint8_t k)
{
    if (k == M_LOOK) {
        look();
    } else if (k == M_STICK) {
        arcade = !arcade;
        saved.arcade = arcade;
    } else if (k == M_MUSIC) {
        music_on = !music_on;
        saved.music = music_on;
        if (!music_on)
            music_stop();
        else
            music_play(state == ST_TITLE ? SONG_TITLE : level % 3);
        if (state == ST_PAUSE)
            music_pause(true);
    } else {
        return false;
    }
    save_store();
    return true;
}

static void begin_level(void)
{
    gfx_light();
    gfx_reset();
    gfx_logo(false);
    hud_reset();
    enter(ST_FLY);
    phase = 0;
    heading(BIG_MISSION, level + 1, 150);
    music_play(level % 3);
    engine_start();
}

static void menu_sound(uint8_t id)
{
    sfx_quiet = false;
    sfx_play(id, SFX_PRI_EVENT);
    sfx_quiet = state == ST_TITLE;
}

/* Up, down and the rest, for the options from first on; the one that's been chosen, or NONE */
static uint8_t menu(uint8_t first)
{
    uint8_t was = choice;
    if (pressed(IN_UP))
        choice = choice == first ? menu_end() - 1 : choice - 1;
    if (pressed(IN_DOWN))
        choice = choice == menu_end() - 1 ? first : choice + 1;
    if (choice != was)
        menu_sound(SFX_MOVE);
    if (choice >= M_LOOK && choice < M_QUIT && pressed(IN_LEFT | IN_RIGHT | IN_GO)) {
        menu_sound(SFX_MOVE);
        turn_option(choice);
        return NONE;
    }
    return pressed(IN_GO) ? choice : NONE;
}

/* Back to the monitor, or a launcher */
static void quit(void)
{
    engine_stop();
    music_stop();
    exit(0);
}

static void title(void)
{
    if (pressed(IN_LOOK)) {
        look();
        save_store();
        title_page();
    }
    if (pressed(0xFF) && page) {
        page = 0;
        clock_ = 0;
        title_page();
        return;
    }
    if (pressed(0xFF)) {
        uint8_t k = menu(0);
        clock_ = 0;
        if (launched && pressed(IN_BACK)) { /* it only points there: nobody leaves by accident */
            if (choice != M_QUIT)
                menu_sound(SFX_MOVE);
            choice = M_QUIT;
        } else if (pressed(IN_START) && choice < M_LOOK) {
            k = choice;
        }
        if (k == M_QUIT)
            quit();
        if (k != NONE) {
            menu_sound(SFX_LAND);
            sfx_quiet = false;
            score = 0;
            sim_start(k, debug_level);
            begin_level();
            return;
        }
        options(0, TITLE_ROW);
    }
    if (clock_ > 600) {
        clock_ = 0;
        page ^= 1;
        title_page();
    }
    if (steps > 1800 || crashes) {      /* the demo's war starts again */
        sim_start(DEMO, 0);
        gfx_reset();
        phase = 0;
    }
}

/* ---------------------------------------------------------------- the war */

/* The next picture's place in the step; the step itself when it's due */
static void war(uint8_t n)
{
    phase += n;
    if (phase < 6)
        return;
    phase -= 6;
    if (phase > 5)
        phase = 5;
    uint8_t keys = input_fly();
    if (o_y[0] < ground[o_x[0] + 8] + 20) /* no bombs with the wheels on the ground: in 1984 that was the end of you */
        keys &= (uint8_t)~K_BOMB;
    sim_step(keys);
    for (uint8_t i = 0; i < PLANES; i++)
        sim_hash = (sim_hash << 5 | sim_hash >> 27) ^ (uint16_t)o_x[i] ^ ((uint32_t)(uint16_t)o_y[i] << 16);
}

static void pause_page(void)
{
    static const uint8_t word[2] = {BIG_PAUSED};
    text_panel(MENU_COL, 8, MENU_W, 9);
    text_big((40 - word[1]) / 2, 8, word[0], word[1]);
    options(M_RESUME, 10);
}

static void flying(uint8_t n)
{
    static bool warned;
    if (pressed(IN_LOOK)) {
        look();
        save_store();
        return;
    }
    if (pressed(IN_START) && !ending) {
        enter(ST_PAUSE);
        choice = M_RESUME;
        music_pause(true);
        engine_stop();
        sfx_stop(LANE_FALL);
        sfx_stop_pcm();
        pause_page();
        return;
    }
    uint8_t was = o_state[0], lost = crashes, end = ending;
    war(n);
    if (o_state[0] != was) {
        if (o_state[0] == STALLED)
            message(C_RED, "STALL! PUSH THE NOSE DOWN", 100);
        else if (was == STALLED && o_state[0] == FLYING)
            message(C_GREEN, "FLYING AGAIN", 50);
    }
    if (crashes != lost && !ending) {
        static char s[20];
        uint8_t left = MAX_CRASH - crashes;
        sprintf(s, "%u PLANE%s LEFT", left, left == 1 ? "" : "S");
        message(C_GOLD, s, 120);
    }
    if (o_state[0] <= STALLED && !ending)
        engine_start();
    if (ending && !end) {
        if (ending == WINNER) {
            engine_stop();
            music_play_once(SONG_WIN);
            heading(BIG_WON, 0, 600);
        } else {
            music_play_once(SONG_OVER);
            heading(BIG_LOST, 0, 600);
        }
    }
    bool low = p_fuel[0] < MAX_FUEL / 6;
    if (low && !warned && o_state[0] == FLYING) {
        message(C_RED, pad_on ? "LOW ON FUEL: B FLIES YOU HOME" : "LOW ON FUEL: H FLIES YOU HOME", 150);
        sfx_play(SFX_WARN, SFX_PRI_EVENT);
    }
    warned = low;
    static bool told;
    if (clock_ < 60)
        told = false;
    if (!told && !message_left && clock_ > 300 && !level && !crashes && !p_at_home[0] && o_state[0] == FLYING && !p_going_home) {
        told = true;
        message(C_WHITE, pad_on ? "B: FLY HOME" : "H: FLY HOME", 200);
    }
    if (p_at_home[0] && !p_speed[0] && !message_left && clock_ > 200 && !score)
        message(C_WHITE, pad_on ? (arcade ? "RIGHT: THROTTLE   UP: CLIMB" : "RIGHT: THROTTLE   BACK: CLIMB") : arcade ? "X: THROTTLE   UP: CLIMB" : "X: THROTTLE   COMMA: CLIMB", 200);
    if (!level_over)
        return;
    engine_stop();
    if (ending == WINNER) {
        enter(ST_BONUS);
        static const uint8_t word[2] = {BIG_BONUS};
        text_panel(MENU_COL, 9, MENU_W, 4);
        text_big((40 - word[1]) / 2, 9, word[0], word[1]);
        return;
    }
    for (rank = 0; rank < SCORES && score <= saved.score[rank]; rank++) {}
    if (rank == SCORES || score <= 0) {
        to_title();
        return;
    }
    for (uint8_t i = SCORES - 1; i > rank; i--) {
        saved.score[i] = saved.score[i - 1];
        memcpy(saved.name[i], saved.name[i - 1], 4);
    }
    saved.score[rank] = score;
    strcpy(saved.name[rank], "AAA");
    letter = 0;
    enter(ST_ENTRY);
}

static void paused(void)
{
    if (!pressed(0xFF))
        return;
    if (pressed(IN_LOOK)) {
        look();
        save_store();
    }
    uint8_t k = menu(M_RESUME);
    if (k == M_RESUME || (pressed(IN_START | IN_BACK) && !pressed(IN_GO))) { /* Start goes on, whatever is chosen */
        enter(ST_FLY);
        music_pause(false);
    } else if (k == M_QUIT) {
        music_stop();
        to_title();
    } else {
        pause_page();
    }
}

/* Every plane that's left is worth more than the last */
static void bonus(void)
{
    static uint8_t inc;
    if (clock_ < 30) {
        inc = 0;
        return;
    }
    if (clock_ < 45)
        return;
    clock_ = 30;
    if (crashes < MAX_CRASH) {
        static char s[24];
        crashes++;
        inc += 25;
        score += inc;
        sprintf(s, "PLANE %u     +%u ", crashes, inc);
        text_centre(12, C_PANEL << 4 | C_WHITE, s);
        sfx_play(SFX_COUNT_UP, SFX_PRI_EVENT);
    } else if (++inc > 129) {
        sim_start(mode, level + 1);
        begin_level();
    }
}

static void entry(void)
{
    if (clock_ < 3) {
        text_panel(2, 8, 36, 7);
        text_centre(8, C_PANEL << 4 | C_GOLD, "A NAME FOR THE SQUADRON'S BOARD");
        letter = 0;
    }
    char *s = saved.name[rank];
    if (pressed(IN_UP))
        s[letter] = s[letter] == 'Z' ? 'A' : s[letter] + 1;
    if (pressed(IN_DOWN))
        s[letter] = s[letter] == 'A' ? 'Z' : s[letter] - 1;
    if (pressed(IN_UP | IN_DOWN))
        sfx_play(SFX_MOVE, SFX_PRI_EVENT);
    if (pressed(IN_LEFT) && letter)
        letter--;
    if (pressed(IN_RIGHT) && letter < 2)
        letter++;
    if (pressed(IN_GO)) {
        sfx_play(SFX_LAND, SFX_PRI_EVENT);
        if (++letter == 3) {
            save_store();
            to_title();
            page = 1;
            title_page();
            return;
        }
    }
    text_centre(10, C_PANEL << 4 | C_WHITE, number(score));
    for (uint8_t k = 0; k < 3; k++) {
        char c[4] = {' ', s[k], ' ', 0};
        bool on = k == letter;
        uint8_t col = 15 + k * 3;
        text(col, 12, C_PANEL << 4 | C_GOLD, on ? " ^ " : "   ");
        text(col, 13, on ? C_PICK << 4 | C_GOLD : C_PANEL << 4 | C_WHITE, c);
        text(col, 14, C_PANEL << 4 | C_GOLD, on ? " _ " : "   ");
    }
}

int main(void)
{
    launched = ria_attr_get(RIA_ATTR_LAUNCHER) > 0;
    save_load();
    old = saved.old;
    arcade = saved.arcade;
    music_on = saved.music;
    gfx_init();
    input_init();
    music_init();
    sfx_init();
    gfx_look();
    to_title();
    uint8_t vs = RIA.vsync;
    for (;;) {
        while (vs == RIA.vsync) {}
        uint8_t n = RIA.vsync - vs;
        vs += n;
        gfx_show();
        pictures++;
        took[n > 3 ? 3 : n]++;
        if (n > 1)
            late++;
        for (uint8_t i = n > 4 ? 4 : n; i; i--)
            sfx_update();
        music_update(n);
        input_update();
        clock_ += n;
        switch (state) {
        case ST_TITLE:
            war(n);
            title();
            break;
        case ST_FLY:
            message_step(n);
            flying(n);
            break;
        case ST_PAUSE:
            paused();
            break;
        case ST_BONUS:
            bonus();
            break;
        case ST_ENTRY:
            entry();
        }
        if (state == ST_FLY)
            engine_update();
        hud_update();
        gfx_build(phase);
        vs = (uint8_t)(RIA.vsync - vs) > 8 ? RIA.vsync : vs; /* a new look or a new level takes a while: that isn't made up */
    }
}
