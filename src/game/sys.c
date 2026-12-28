/* Main memory: the interrupt, the sound, the keys, and what the rules need. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>
#include <z80.h>

#include "irq/irq.h"
#include "copper/copper.h"
#include "input/input.h"
#include "game/game.h"

volatile uint8_t ticks;
uint8_t hz60;
orig_read_t tape_block = { 0, 7117, 31749, PAGE_BLOCK, 0 };

static uint8_t vectors[64];

/* ---- the original's bytes ---- */

uint8_t orig8(uint16_t a)
{
    a -= ORIG_FIRST;
    ZXN_WRITE_MMU3(PAGE_ORIG + (uint8_t)(a >> 13));
    return *SP_PTR(WIN3 + (a & 0x1FFF));
}

uint16_t orig16(uint16_t a)
{
    uint8_t low = orig8(a);

    return (uint16_t)orig8(a + 1) << 8 | low;
}

void orig_set(uint16_t a, uint8_t v)
{
    a -= ORIG_FIRST;
    ZXN_WRITE_MMU3(PAGE_ORIG + (uint8_t)(a >> 13));
    *SP_PTR(WIN3 + (a & 0x1FFF)) = v;
}

uint8_t random_now(void) __naked __preserves_regs(b,c,d,e,h,iyl,iyh)
{
__asm
    ld a,r
    ld l,a
    ret
__endasm;
}
/* C has no way to read R. */

/* ---- keys ---- */

uint8_t control[2] = { 0, 4 };
static uint8_t seen[2], steady[2];

uint8_t row_read(uint8_t high) { return (uint8_t)~z80_inp((uint16_t)high << 8 | 0xFE) & 0x1F; }

#define KEYS_ALL    0xC0E5      /* the original's tables: what each key of a half row does */
#define KEYS_STICK1 0xC10D
#define KEYS_STICK2 0xC112
#define KEYS_PROTEK 0xC117

static uint8_t keys_of(uint8_t high, uint16_t table)
{
    uint8_t k = row_read(high), v = 0;

    for (; k; k >>= 1, ++table)
        if (k & 1)
            v |= orig8(table);
    return v;
}

static uint8_t control_read(uint8_t n)
{
    uint8_t v = 0, high = 0x7F;
    uint16_t table = KEYS_ALL;

    switch (control[n]) {
    case 0:
        for (; table != KEYS_STICK1; table += 5) {
            v |= keys_of(high, table);
            high = high >> 1 | 0x80;
        }
        return v;
    case 1:
        return keys_of(0xEF, KEYS_PROTEK) | keys_of(0xF7, KEYS_PROTEK + 5);
    case 2:
        return sp_joy1_read() & 0x1F;
    case 3:
        /* with one player for both sticks, each of them works */
        if (control[0] != 3 || control[1] != 3)
            return keys_of(0xEF, KEYS_STICK1) | keys_of(0xF7, KEYS_STICK2);
        return n ? keys_of(0xF7, KEYS_STICK2) : keys_of(0xEF, KEYS_STICK1);
    }
    return 0;
}

/* An input counts when it is the same in two frames. */
void inputs_read(void)
{
    uint8_t n, v;

    for (n = 0; n != 2; ++n) {
        v = n && !human_yamo ? 0 : control_read(n);
        if (v == seen[n])
            steady[n] = v;
        seen[n] = v;
    }
    n = human_yamo && two_players && player == 2;
    input_a = steady[n];
    input_b = steady[n ^ 1];
}

void keys_up(void)
{
    while (row_read(0))
        tick_wait();
}

void key_wait(void)
{
    keys_up();
    while (!row_read(0))
        tick_wait();
    keys_up();
}

/* ---- sound ----
 *
 * The original switches its speaker after counted loops. Here the same times
 * add up to a level for each video line, and the copper writes one to the DAC at
 * each line. wave is a ring: the program writes at wave_in, the interrupt reads
 * at wave_out. The speaker stays as it is when the ring is empty.
 */
#define LINE_T     224          /* T-states of the original in a line */
#define LINES      312          /* of the copper's list */
#define LOW        0x40
#define WAVE       1024

uint8_t wave[WAVE];
volatile uint16_t wave_in, wave_out;
static uint8_t line_left = LINE_T, line_on, speaker;
static uint16_t frame_lines;
static uint8_t quiet;
static uint8_t still = LOW;     /* what the DAC keeps after the last sample */

uint8_t tune_on, stand_still;
static uint16_t phrases, notes, wave_at, wave_first, times;

static void line_put(void)
{
    uint16_t next = (wave_in + 1) & (WAVE - 1);

    if (next != wave_out) {
        wave[wave_in] = LOW + (line_on >> 1);
        wave_in = next;
    }
    line_left = LINE_T;
    line_on = 0;
}

/* The speaker stays as it is for t T-states. */
static void hold(uint16_t t)
{
    while (t >= line_left) {
        if (speaker)
            line_on += line_left;
        t -= line_left;
        line_put();
    }
    line_left -= (uint8_t)t;
    if (speaker)
        line_on += (uint8_t)t;
}

static void wave_clear(void)
{
    intrinsic_di();
    wave_in = wave_out = 0;
    intrinsic_ei();
    line_left = LINE_T;
    line_on = 0;
}

void tune_stop(void)
{
    tune_on = 0;
    wave_clear();
}

/* A sound is a list of phrases, a phrase a list of notes. A note has a wave, how
 * often it repeats, and a pause. A wave is a list of times between changes of the
 * speaker. A 0 ends each list. */
void tune_start(uint16_t address)
{
    tune_stop();
    phrases = address;
    notes = 0;
    times = 0;
    tune_on = 1;
}

#define pending() ((uint16_t)(wave_in - wave_out) & (WAVE - 1))

void tune_more(void)
{
    uint16_t n;

    while (tune_on && pending() < 700) {
        if (times) {
            n = orig16(wave_at);
            if (n) {
                speaker ^= 1;
                wave_at += 2;
                hold(n * 26 + 92);
                continue;
            }
            hold(100);
            wave_at = wave_first;
            if (!--times) {
                n = orig16(notes - 2);
                n = orig16(n + 4);
                for (; n > 2000; n -= 2000)
                    hold(52000);
                hold(n * 26);
            }
            continue;
        }
        n = notes ? orig16(notes) : 0;
        if (!n) {
            notes = orig16(phrases);
            phrases += 2;
            if (!notes) {
                line_put();
                tune_on = 0;
            }
            continue;
        }
        notes += 2;
        wave_at = wave_first = orig16(n);
        times = orig16(n + 2);
    }
}

/* What the rules ask for. */
void sound(uint8_t n)
{
    uint8_t c, a;
    static uint8_t noise;

    switch (n) {
    case SND_CLICK:
        if (tune_on || pending())
            return;
        speaker ^= 1;
        line_put();
        wave[(wave_in - 1) & (WAVE - 1)] = speaker ? LOW + LINE_T / 2 : LOW;
        return;
    case SND_STRIKE:
        tune_stop();
        for (c = 0xF5; c; ++c) {
            if (!noise)
                ++noise;
            a = noise & 1;
            noise >>= 1;
            if (a)
                noise ^= 0xA6;
            if (noise & 0x10)
                speaker ^= 1;
            hold((uint16_t)c * 13 + 100);
        }
        line_put();
        return;
    case SND_DEAD:
        tune_start(TUNE_DEAD);
        stand_still = 1;
        return;
    case SND_LAMP:
        tune_start(TUNE_LAMP);
        return;
    }
}

/* Writes n samples from `from` to the copper's list, from the low byte of the
 * address in its memory. A sample is the low byte of a MOVE, 4 bytes from the
 * next one. When send_still is not 0, all of them are the first. */
static const uint8_t *send_from;
static uint8_t send_n, send_at, send_still;

static void samples_send(void) __naked __preserves_regs(d,e,iyl,iyh)
{
__asm
    ld a,(_send_still)
    or a,a
    ld a,0x23                   ; inc hl
    jr z,samples_step
    xor a,a                     ; nop
samples_step:
    ld (samples_inc),a
    ld hl,(_send_from)
    ld a,(_send_n)
    ld b,a
    ld a,(_send_at)
    ld c,a
samples_loop:
    ld a,c
    nextreg 0x61,a
    add a,4
    ld c,a
    ld a,(hl)
samples_inc:
    inc hl
    nextreg 0x60,a
    djnz samples_loop
    ret
__endasm;
}
/* The same in C:
static void samples_send(void)
{
    const uint8_t *p = send_from;
    uint8_t n = send_n, at = send_at;

    do {
        ZXN_NEXTREGA(REG_COPPER_CONTROL_L, at);
        ZXN_NEXTREGA(REG_COPPER_DATA, *p);
        at += 4;
        if (!send_still)
            ++p;
    } while (--n);
}
 */

/* A frame of samples, from the line that the beam comes to next. */
static void wave_frame(void)
{
    uint16_t have = pending(), todo = frame_lines, line, n;

    if (!have) {
        if (quiet)
            return;
        quiet = 1;
    } else
        quiet = 0;
    line = ((uint16_t)(ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H) & 1) << 8 | ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L)) + 3;
    if (line >= frame_lines)
        line -= frame_lines;
    while (todo) {
        n = 64 - (line & 63);           /* to the end of 256 bytes */
        if (n > frame_lines - line)
            n = frame_lines - line;
        if (n > todo)
            n = todo;
        if (have) {
            if (n > have)
                n = have;
            if (n > WAVE - wave_out)
                n = WAVE - wave_out;
            send_still = 0;
            send_from = wave + wave_out;
            still = wave[wave_out + n - 1];
            wave_out = (wave_out + n) & (WAVE - 1);
            have -= n;
        } else {
            send_still = 1;
            send_from = &still;
        }
        ZXN_NEXTREGA(REG_COPPER_CONTROL_H, 0xC0 | (uint8_t)(line >> 6));
        send_at = (uint8_t)(line << 2) + 3;
        send_n = (uint8_t)n;
        samples_send();
        todo -= n;
        line += n;
        if (line == frame_lines)
            line = 0;
    }
}

/* ---- the frame interrupt ---- */

static void frame(void)
{
    wave_frame();
    ++ticks;
}

void tick_wait(void)
{
    uint8_t t = ticks;

    while (t == ticks)
        intrinsic_halt();
}

/* A line of the copper's list: wait, then write the DAC. */
static uint16_t line_code[2];

void sys_start(void)
{
    uint16_t n;
    uint8_t *table = vectors + (0x20 - ((uint8_t)(uint16_t)vectors & 0x1F));

    hz60 = sp_video_is_60hz();
    frame_lines = hz60 ? 262 : LINES;
    ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | 0x08);     /* the DACs on */
    sp_copper_mode(SP_COPPER_STOP);
    line_code[1] = SP_COPPER_MOVE(0x2D, LOW);
    for (n = 0; n != LINES; ++n) {
        line_code[0] = SP_COPPER_WAIT(n, 0);
        sp_copper_load(n * 2, line_code, 2);
    }
    line_code[0] = SP_COPPER_HALT;
    sp_copper_load(LINES * 2, line_code, 1);
    sp_copper_mode(SP_COPPER_FRAME);
    sp_irq_im2_on(table, frame);
}
