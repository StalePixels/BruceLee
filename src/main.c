/* Start-up, then the game: the order of its scenes, and the time. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "mem/mem.h"
#include "game/game.h"

#define VIEW        SP_BANK16(BANK_VIEW)
#define RULES       SP_BANK16(BANK_RULES)
#define RESULT      (uint8_t)(uint16_t)

static uint8_t sixth;
uint8_t game_key;                       /* the original's keys: what the player asked for */
#define KEY_NEW     1

/* A frame: the picture that is ready goes on the screen, and the sound goes on. */
static void frame_next(void)
{
    tick_wait();
    sp_far16(view_show, VIEW);
    tune_more();
}

/* n frames of 1/50 second, at 60 Hz too. */
static void frames_wait(uint8_t n)
{
    for (; n; --n) {
        frame_next();
        if (hz60 && ++sixth == 5) {
            sixth = 0;
            frame_next();
        }
    }
}

/* A tune, until its end or a key. */
static void tune_play(uint16_t address)
{
    if (!sound_on)
        return;
    keys_up();
    tune_start(address);
    do
        frame_next();
    while (tune_on && !row_read(0));
    tune_stop();
    keys_up();
}

/* The keys that work during play: CAPS SHIFT and SPACE for a new game, ENTER for
 * a pause, SYMBOL SHIFT for the sound. */
static void game_keys(void)
{
    game_key = 0;
    if (row_read(0x7F) & 1 && row_read(0xFE) & 1) {
        game_key = KEY_NEW;
        keys_up();
        return;
    }
    if (row_read(0xBF) & 1) {
        sp_far16_ptr(view_message, (void *)TEXT_PAUSE, VIEW);
        keys_up();
        while (!(row_read(0xBF) & 1))
            tick_wait();
        keys_up();
        sp_far16_ptr(view_message, 0, VIEW);
        return;
    }
    if (row_read(0x7F) & 2) {
        sound_on ^= 1;
        if (!sound_on)
            tune_stop();
        keys_up();
    }
}

/* A room, until something ends it. */
static uint8_t room_play(void)
{
    uint8_t r;

    sp_far16(room_enter, RULES);
    sp_far16(view_room, VIEW);
    if (room == 19)
        sp_far16_ptr(view_message, (void *)TEXT_END, VIEW);
    for (;;) {
        frame_next();
        if (hz60 && ++sixth == 6) {
            /* 50 passes in 60 frames */
            sixth = 0;
            continue;
        }
        game_keys();
        if (game_key)
            return PASS_LOST;
        inputs_read();
        sp_far16(rules_tick, RULES);
        r = RESULT sp_far16(rules_pass, RULES);
        sp_far16(view_next, VIEW);
        if (stand_still) {
            stand_still = 0;
            while (tune_on)
                frame_next();
        }
        if (r != PASS_ON)
            return r;
    }
}

static void game(void)
{
    uint8_t n;

    sp_far16(game_new, RULES);
    for (;;) {
        switch (room_play()) {
        case PASS_FLASH:
            for (n = 0; n != 64; ++n) {
                sp_far16(view_flash, VIEW);
                frames_wait(4);
            }
            if (RESULT sp_far16(room_leave, RULES) == PASS_ROOM)
                break;
            /* fall through */
        case PASS_LOST:
            if (game_key)
                return;
            n = RESULT sp_far16(life_lost, RULES);
            if (!n) {
                sp_far16_ptr(view_message, (void *)TEXT_OVER, VIEW);
                key_wait();
                return;
            }
            frames_wait(50);
            break;
        case PASS_WON:
            tune_play(TUNE_TITLE);
            sp_far16(game_again, RULES);
            break;
        }
    }
}

/* The menu: A to D change a line, ENTER starts. */
static void menu(void)
{
    uint8_t k;

    two_players = human_yamo = 0;
    control[0] = 0;
    control[1] = 4;
    sp_far16(menu_page, VIEW);
    for (;;) {
        frame_next();
        if (row_read(0xFD) & 1) {               /* A */
            two_players ^= 1;
            k = 0;
        } else if (row_read(0x7F) & 0x10) {     /* B */
            human_yamo ^= 1;
            control[1] = human_yamo ? 0 : 4;
            k = 1;
        } else if (row_read(0xFE) & 8) {        /* C */
            control[0] = (control[0] + 1) & 3;
            k = 2;
        } else if (row_read(0xFD) & 4 && human_yamo) {  /* D */
            control[1] = (control[1] + 1) & 3;
            k = 3;
        } else if (row_read(0xBF) & 1) {
            keys_up();
            return;
        } else {
            if (row_read(0x7F) & 2) {
                sound_on ^= 1;
                keys_up();
            }
            continue;
        }
        sp_far16_u8(menu_line, k, VIEW);
        keys_up();
    }
}

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);          /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    if (sp_far16(view_load, VIEW)) {
        ZXN_NEXTREG(REG_FALLBACK_COLOR, 0xE0);  /* the card failed: a red screen */
        layer2_on(0);
        for (;;)
            ;
    }
    sp_far16(view_start, VIEW);
    sys_start();
    for (;;) {
        sound_on = 1;
        sp_far16(title_page, VIEW);
        tune_play(TUNE_TITLE);
        menu();
        game();
    }
}
