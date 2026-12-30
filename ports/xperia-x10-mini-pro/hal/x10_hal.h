/* SPDX-License-Identifier: GPL-3.0-only */
/* The FM-1's hardware, as an Android phone (Sony Ericsson Xperia X10 mini pro, MSM7227, ARM11).
 *
 * SLOOP's sources are compiled as they are (../../firmware/src/felucca.c, one compilation unit). Every
 * register the firmware touches lives behind firmware/hal/fm1_*.h; the headers of the same names in this folder
 * replace them, and all of them come down to this file:
 *
 *   TIMER4 (24 MHz)      clock_gettime
 *   interrupts off / on  a mutex the audio thread holds while it renders a block. As on the FM-1: the audio may cut
 *                        in on the main loop anywhere but between fm1_irq_off and fm1_irq_on, never the other way
 *   ST7789 over SPI      its three commands (window x, window y, write) decoded into a frame buffer
 *   SPI NOR flash        1 MiB in RAM, written behind to a file by sectors
 *   key matrix, knobs    fm1_in, filled by x10_input.h (the phone's keyboard, the touch screen)
 *   USB, UART, core 2    not there
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <sys/time.h>
#include <pthread.h>

/* the firmware brings its own byte-loop memset / memcpy / memcmp (libc.c): kept apart from the real ones */
#define memset x10_fw_memset
#define memcpy x10_fw_memcpy
#define memcmp x10_fw_memcmp

#define FM1_INLINE static inline __attribute__((always_inline))

/* ---------------------------------------------------------------- time --- */
#define FM1_TICKS_PER_US 24u
static inline uint64_t x10_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}
static inline uint32_t fm1_ticks(void) { return (uint32_t)(x10_ns() * 3ull / 125ull); }   /* 24 MHz */
static inline uint32_t fm1_micros(void) { return fm1_ticks() / FM1_TICKS_PER_US; }
static inline void fm1_time_init(void) {}

/* ---------------------------------------------------------- interrupts --- */
static pthread_mutex_t x10_irq_mx = PTHREAD_MUTEX_INITIALIZER;
static volatile pthread_t x10_audio_tid;         /* the thread that renders: "in the interrupt" */
static volatile int x10_audio_has_tid;
static int x10_main_off;                         /* the main loop has the interrupts off (its thread only) */
static inline int x10_in_isr(void) { return x10_audio_has_tid && pthread_equal(pthread_self(), x10_audio_tid); }
static inline void fm1_irq_off(void)             /* (as cli: no nesting count) */
{
    if (x10_in_isr() || x10_main_off)
        return;
    pthread_mutex_lock(&x10_irq_mx);
    x10_main_off = 1;
}
static inline void fm1_irq_on(void)              /* (as sti) */
{
    if (x10_in_isr() || !x10_main_off)
        return;
    x10_main_off = 0;
    pthread_mutex_unlock(&x10_irq_mx);
}
static inline uint32_t irq_save(void) { fm1_irq_off(); return 0; }
static inline void irq_restore(uint32_t f) { (void)f; fm1_irq_on(); }
#define fm1_irq_enable_all() ((void)0)
#define fm1_irq_init() ((void)0)
#define FM1_CRASH_MAGIC 0x43525348u
typedef struct {
    uint32_t magic, count, vec, pc, rets, emu, dbg, sp, psr, icfg, uptime_ms;
    uint32_t etm[4];
    uint32_t early;
} fm1_crash_t;
static fm1_crash_t fm1_crash;
static void fm1_fault(const fm1_crash_t *c);

/* ------------------------------------------ hooks of the port (x10_port.c) --- */
static void x10_main_poll(int new_frame);        /* the main loop looks at its inputs: sleep, present, pause */
static void x10_delay_ms(uint32_t ms);
static inline void fm1_delay_ms(uint32_t ms) { x10_delay_ms(ms); }
static inline void fm1_delay_us(uint32_t us) { usleep(us); }

/* ------------------------------------------------- system, watchdog ... --- */
static struct { uint8_t p3_rst; uint32_t rst_src; uint8_t wdt_con; } fm1_boot;
#define fm1_wdt_arm(t) ((void)0)
#define fm1_wdt_feed() x10_main_poll(1)
#define fm1_wdt_stop() ((void)0)
#define fm1_reset_reason() ((void)0)
#define fm1_supplies_stock() ((void)0)
#define fm1_vdc14() 7u
#define fm1_sysvdd() 15u
#define fm1_cpu1_halt() ((void)0)
#define fm1_mailbox_clear() ((void)0)
static void x10_quit(void);
static void fm1_reboot(void) { x10_quit(); }
static void fm1_enter_uboot(void) {}             /* UPDATE MODE: nothing to update here, the main loop goes on */
enum { FM1_GUARD_STACK = 1, FM1_GUARD_WRITE = 2, FM1_GUARD_BUS = 4, FM1_GUARD_PC = 8 };
#define fm1_guard_enable(w) ((void)0)
#define fm1_guard_lock_top() ((void)0)
extern char _guard0[], _ustack_lo[], _guard1[], _sstack_lo[], _sstack_top[];   /* (main.c names them) */
#define fm1_sp() 0u
#define fm1_ssp() 0u
#define fm1_usp() 0u
#define fm1_timer5_start(isr, prio) ((void)0)
#define fm1_timer5_ack() ((void)0)
/* the second core: none (the MSM7227 has one) */
static uint8_t fm1_c1_on;
static struct { uint32_t bad; } fm1_c1_mb;
#define fm1_cpu1_bar() ((void)0)

/* --------------------------------------------------------------- audio --- */
/* (the port renders with its own loop, any number of blocks at a time: x10_port.c x10_render; audio.c's interrupt
 * handler stays unused) */
#define FM1_AUDIO_HALF 0x80u
/* the interrupt is off until the firmware starts it, after the tracks have their defaults: a render before that
 * would run on a tempo of 0 */
static volatile int x10_audio_on;
#define fm1_audio_init(buf, words, isr, prio) (__sync_synchronize(), x10_audio_on = 1)
#define fm1_audio_pending() 0u
#define fm1_audio_ack_aux(p) ((void)(p))
#define fm1_audio_free_half() 0u
#define fm1_audio_ack_half() ((void)0)
#define fm1_audio_stop() ((void)0)

/* ----------------------------------------------------------------- ADC --- */
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
static volatile int32_t x10_master = 700;        /* 0..1023: the MASTER strip on the touch screen */
static volatile int32_t x10_batt = 600;          /* as the FM-1's divider reads: 531 / 561 / 591 = 1 / 2 / 3 bars */
#define fm1_adc_init() ((void)0)
static inline int32_t fm1_adc_read(uint32_t ch) { return ch == FM1_ADC_MASTER ? x10_master : x10_batt; }

/* ----------------------------------------------------------------- LCD --- */
/* what the panel is told, decoded: 0x2A / 0x2B a window, 0x2C then pixels (RGB565, high byte first) */
#define X10_W 320
#define X10_H 240
#define X10_LCD 240
static uint16_t x10_fb[X10_W * X10_H];           /* the FM-1's screen (left) and the touch strip (right) */
static volatile int x10_dy0 = X10_H, x10_dy1;    /* rows changed since the last present */
static struct { uint8_t cmd; uint32_t x0, x1, y0, y1, x, y; } x10_lcd;
static inline void x10_dirty(int y0, int y1)
{
    if (y0 < x10_dy0) x10_dy0 = y0;
    if (y1 > x10_dy1) x10_dy1 = y1;
}
#define fm1_lcd_backlight_on() ((void)0)
#define fm1_lcd_hw_init() ((void)0)
#define fm1_lcd_baud(b) ((void)0)
#define fm1_lcd_wait() ((void)0)
#define fm1_lcd_deselect() ((void)0)
static inline void fm1_lcd_send_cmd(uint8_t c)
{
    x10_lcd.cmd = c;
    if (c == 0x2C)
        x10_lcd.x = x10_lcd.x0, x10_lcd.y = x10_lcd.y0;
}
static void fm1_lcd_send_data(const void *p, uint32_t n)
{
    const uint8_t *b = p;
    if (x10_lcd.cmd == 0x2A && n >= 4u) {
        x10_lcd.x0 = (uint32_t)b[0] << 8 | b[1];
        x10_lcd.x1 = (uint32_t)b[2] << 8 | b[3];
    } else if (x10_lcd.cmd == 0x2B && n >= 4u) {
        x10_lcd.y0 = (uint32_t)b[0] << 8 | b[1];
        x10_lcd.y1 = (uint32_t)b[2] << 8 | b[3];
    } else if (x10_lcd.cmd == 0x2C) {
        const uint16_t *s = p;
        uint32_t left = n / 2u, y0 = x10_lcd.y;
        while (left && x10_lcd.y <= x10_lcd.y1 && x10_lcd.y < X10_LCD && x10_lcd.x1 < X10_LCD) {
            uint16_t *d = &x10_fb[x10_lcd.y * X10_W + x10_lcd.x];
            uint32_t run = x10_lcd.x1 + 1u - x10_lcd.x, i;
            if (run > left)
                run = left;
            for (i = 0; i < run; i++)
                d[i] = (uint16_t)(s[i] << 8 | s[i] >> 8);
            s += run;
            left -= run;
            x10_lcd.x += run;
            if (x10_lcd.x > x10_lcd.x1)
                x10_lcd.x = x10_lcd.x0, x10_lcd.y++;
        }
        x10_dirty((int)y0, (int)(x10_lcd.y < X10_LCD ? x10_lcd.y + 1u : X10_LCD));
    }
}

/* --------------------------------------------------------------- flash --- */
#define X10_FLASH 0x100000u
static uint8_t x10_flash[X10_FLASH];             /* (all 0xFF until x10_flash_open) */
static uint8_t x10_fl_dirty[X10_FLASH / 0x1000u];
static volatile int x10_fl_any;
static uint32_t x10_fl_ms;                       /* the last write: the file follows when it has been quiet */
static int x10_fl_fd = -1;
#define FL_FAR(fn) (fn)
#define FL_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && \
                               (uint32_t)(n) <= (hi) - (uint32_t)(off))
/* the regions of firmware/hal/fm1_flash.h: projects, samples, presets / settings / FM6 bank / USR4 */
#define FL_STORE_OK(off, n) (FL_IN(off, n, 0x97000u, 0xE0000u) || FL_IN(off, n, 0xFC000u, 0xFF000u) || \
                             FL_IN(off, n, 0xE5000u, 0xE7000u) || FL_IN(off, n, 0xE7000u, 0xFB000u))
#define FL_JEDEC_OK(id) ((id) == 0x856014u)
static inline uint32_t fl_jedec_ram(void) { return 0x856014u; }
#define fl_plain_window_init() ((void)0)
static inline const uint8_t *fm1_xip_ptr(uint32_t off) { return x10_flash + (off & (X10_FLASH - 1u)); }
static inline void x10_fl_touch(uint32_t off)
{
    x10_fl_dirty[(off & (X10_FLASH - 1u)) >> 12] = 1;
    x10_fl_any = 1;
}
static inline int fl_read_ram(uint32_t off, uint8_t *dst, uint32_t n)
{
    if (!FL_IN(off, n, 0u, X10_FLASH))
        return -2;
    __builtin_memcpy(dst, x10_flash + off, n);
    return 0;
}
static inline int fl_erase4k_ram(uint32_t off, uint32_t *took)
{
    *took = 0;
    if (!FL_STORE_OK(off, 0x1000u) || (off & 0xFFFu))
        return -1;
    __builtin_memset(x10_flash + off, 0xFF, 0x1000u);
    x10_fl_touch(off);
    return 0;
}
static inline int fl_write(uint32_t off, const uint8_t *src, uint32_t n)
{
    uint32_t i;
    if (!FL_STORE_OK(off, n))
        return -1;
    for (i = 0; i < n; i++)
        x10_flash[off + i] &= src[i];            /* (NOR: a program only clears bits) */
    for (i = off & ~0xFFFu; i < off + n; i += 0x1000u)
        x10_fl_touch(i);
    return 0;
}

/* ----------------------------------------------------- keys, knobs, LEDs --- */
#define FM1_NCOL 11u
#define FM1_NKEY 41u
#define FM1_NENC 7u
/* key id at (column, row): only the LED picture uses it here (ui_input.c ui_leds) */
static const int8_t FM1_KEYMAP[6][FM1_NCOL] = {
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
    {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
    { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};
static volatile struct {
    uint32_t notes, buttons;                     /* as debounced: bit n = note key n (0 = F3 .. 26 = G5), button i */
    uint32_t pressed, released, notes_pressed;   /* edges not taken yet */
    int16_t enc_steps[FM1_NENC];                 /* + = clockwise */
    uint32_t frames;
} fm1_in;
static volatile uint32_t fm1_remote_btn;
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_bg[FM1_NCOL];
static volatile uint16_t fm1_led_bg_ns;
#define fm1_input_init() ((void)0)
#define fm1_input_tick() ((void)0)
static uint32_t x10_btn_late;                    /* buttons let go, not passed on yet */
static pthread_mutex_t x10_in_mx = PTHREAD_MUTEX_INITIALIZER;    /* fm1_in: the input threads and the main loop */
static pthread_cond_t x10_in_cv = PTHREAD_COND_INITIALIZER;      /* something came in */

static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s;
    if (!fm1_in.enc_steps[e % FM1_NENC])
        return 0;
    pthread_mutex_lock(&x10_in_mx);
    s = fm1_in.enc_steps[e % FM1_NENC];
    fm1_in.enc_steps[e % FM1_NENC] = 0;
    pthread_mutex_unlock(&x10_in_mx);
    return s;
}
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t p;
    x10_main_poll(0);
    pthread_mutex_lock(&x10_in_mx);
    if (x10_btn_late & ~fm1_in.pressed) {        /* let go, and the press has been seen by now */
        uint32_t up = x10_btn_late & ~fm1_in.pressed;
        x10_btn_late &= ~up;
        fm1_in.buttons &= ~up;
        fm1_in.released |= up;
    }
    p = fm1_in.pressed;
    if (released)
        *released = fm1_in.released;
    fm1_in.pressed = fm1_in.released = 0;
    pthread_mutex_unlock(&x10_in_mx);
    return p;
}
static uint32_t fm1_input_note_edges(void)
{
    uint32_t p;
    pthread_mutex_lock(&x10_in_mx);
    p = fm1_in.notes_pressed;
    fm1_in.notes_pressed = 0;
    pthread_mutex_unlock(&x10_in_mx);
    return p;
}
static void fm1_led_key(uint32_t id, int on)
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] == (int8_t)id) {
                if (on)
                    fm1_led[p] |= (uint8_t)(1u << r);
                else
                    fm1_led[p] &= (uint8_t)~(1u << r);
            }
}

/* ----------------------------------------------------------- USB, UART --- */
#define fm1_usb_reset() ((void)0)
#define fm1_usb_attach(p) ((void)(p))
#define fm1_usb_off() ((void)0)
#define fm1_usb_sie_on() 0u
#define fm1_usb_sie_wr_start(r, v) ((void)(r), (void)(v))
#define fm1_usb_sie_rd_start(r) ((void)(r))
#define fm1_usb_sie_done() 1u
#define fm1_usb_sie_data() 0u
#define fm1_usb_ep0_buf(p) ((void)(p))
#define fm1_usb_ep_txbuf(e, p) ((void)(p))
#define fm1_usb_ep_rxbuf(e, p) ((void)(p))
#define fm1_usb_ep0_send(p, n) ((void)(p), (void)(n))
#define fm1_usb_ep_send(e, p, n) ((void)(p), (void)(n))
#define fm1_usb_ep4_txbuf(p) ((void)(p))
#define fm1_usb_ep4_send(p, n) ((void)(p), (void)(n))
#define fm1_usb_rx_sync() ((void)0)
#define fm1_usb_ep_enable(eps) ((void)(eps))
#define fm1_usb_sof_take() 0u
#define fm1_uart1_midi_init(ring, len) ((void)(ring))
#define fm1_uart1_rx_take() 0u
static inline int fm1_mem_readable(uint32_t a, uint32_t n) { (void)a; (void)n; return 0; }
static inline uint8_t fm1_peek8(uint32_t a) { (void)a; return 0; }
