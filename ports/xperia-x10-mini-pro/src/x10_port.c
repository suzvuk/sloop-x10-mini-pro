/* SPDX-License-Identifier: GPL-3.0-only */
/* SLOOP on the Xperia X10 mini pro: the firmware (compiled as it is), its main loop as a thread, its audio
 * interrupt as x10_render(), its screen as x10_front. The rest of the phone is in x10_android.c (or host.c). */
#include "x10_hal.h"
#include "x10_port.h"

#define FELUCCA_FLASH 1
#define FELUCCA_OTA 0                            /* no update entry, no SysEx editor */
#define FELUCCA_CDC 0
#define FELUCCA_UAC 0
#define FELUCCA_UART 1
#define FELUCCA_CPU1 0
#define FELUCCA_ICONS 1
#include "../fw/src/felucca.c"                   /* build/fw: links to ../../firmware/src and to hal/ */
#undef memset
#undef memcpy
#undef memcmp

/* the linker's symbols of the FM-1's memory map: only fm1_cstart uses them, and it never runs here */
uint32_t _data_start[1], _data_end[1], _data_load[1], _bss_start[1], _bss_end[1], _pool_start[1], _pool_end[1],
    _rt_start[1], _rt_end[1], _rt_load[1], _c1_start[1], _c1_end[1], _c1_load[1], _lr_start[1], _lr_end[1];
char _ustack_lo[4], _ustack_top[4], _sstack_lo[4], _sstack_top[4];

#include "x10_input.h"
#include "x10_panel.h"

/* --------------------------------------------------------- flash file --- */
static char x10_dir[256];
static void x10_path(char *b, size_t n, const char *name) { snprintf(b, n, "%s/%s", x10_dir, name); }
/* (lseek + read / write: pread and pwrite fail on Android 2.1. One thread uses the file) */
static int x10_file(int put, uint32_t off, uint8_t *b, uint32_t n)      /* bytes done */
{
    uint32_t k = 0;
    ssize_t r;
    if (x10_fl_fd < 0 || lseek(x10_fl_fd, (off_t)off, SEEK_SET) != (off_t)off)
        return 0;
    while (k < n && (r = put ? write(x10_fl_fd, b + k, n - k) : read(x10_fl_fd, b + k, n - k)) > 0)
        k += (uint32_t)r;
    return (int)k;
}
static int x10_fl_err;                           /* the file does not take what is written: the phone's memory is full? */
static void x10_flash_open(void)
{
    char p[300];
    uint32_t n;
    memset(x10_flash, 0xFF, sizeof x10_flash);
    x10_path(p, sizeof p, "fm1_flash.bin");
    x10_fl_fd = open(p, O_RDWR | O_CREAT, 0600);
    n = (uint32_t)x10_file(0, 0, x10_flash, X10_FLASH);
    if (n < X10_FLASH) {                         /* new: an erased chip, its room taken now */
        memset(x10_flash + n, 0xFF, X10_FLASH - n);
        x10_fl_err = x10_file(1, n, x10_flash + n, X10_FLASH - n) != (int)(X10_FLASH - n);
    }
}
static void x10_flash_sync(int now)              /* main loop: the changed sectors, once the writes have stopped */
{
    static uint8_t seen;
    static uint32_t warned;
    uint32_t i;
    if (x10_fl_err && fm1_ms - warned > 20000u && !now) {
        warned = fm1_ms;
        ui_message("NOT SAVED: PHONE FULL?");
    }
    if (!x10_fl_any)
        return;
    if (!now && !seen) {                         /* (a save is several erases and programs: after the last) */
        seen = 1;
        x10_fl_ms = fm1_ms;
        return;
    }
    if (!now && fm1_ms - x10_fl_ms < (x10_fl_err ? 5000u : 200u))
        return;
    seen = 0;
    x10_fl_any = 0;
    x10_fl_err = 0;
    for (i = 0; i < sizeof x10_fl_dirty; i++)
        if (x10_fl_dirty[i]) {
            x10_fl_dirty[i] = 0;
            if (x10_file(1, i * 0x1000u, x10_flash + i * 0x1000u, 0x1000u) != 0x1000)
                x10_fl_dirty[i] = 1, x10_fl_any = 1, x10_fl_err = 1;
        }
    if (fsync(x10_fl_fd))
        x10_fl_err = 1;
}
static void x10_cfg(int save)                    /* the MASTER strip (a potentiometer keeps its place) */
{
    char p[300];
    int fd, v;
    x10_path(p, sizeof p, "x10.cfg");
    if ((fd = open(p, save ? O_RDWR | O_CREAT | O_TRUNC : O_RDONLY, 0600)) < 0)
        return;
    v = x10_master;
    if (save)
        v = (int)write(fd, &v, sizeof v);
    else if (read(fd, &v, sizeof v) == (ssize_t)sizeof v && v >= 0 && v <= 1023)
        x10_master = v;
    close(fd);
}

/* ------------------------------------------------------------- audio --- */
static volatile uint64_t x10_audio_ns;           /* when a block was last rendered */
static x10_stats_t x10_st;
static void x10_tick(void)                       /* the FM-1's 10 kHz timer: here it only counts ms (irq mutex held) */
{
    fm1_timer5_irq();
}
void x10_render(int16_t *out, uint32_t frames)
{
    int32_t o[2 * CTL];
    uint32_t b, i, us, budget = (uint32_t)((uint64_t)frames * 1000000u / FS);
    uint64_t t0 = x10_ns();
    static uint8_t over;
    if (!x10_audio_on) {                         /* still booting */
        memset(out, 0, frames * 4u);
        return;
    }
    x10_audio_tid = pthread_self();
    x10_audio_has_tid = 1;
    x10_keys_tick();
    for (b = 0; b + CTL <= frames; b += CTL) {
        uint64_t l0 = x10_ns(), l1;
        pthread_mutex_lock(&x10_irq_mx);
        l1 = x10_ns() - l0;
        if (l1 / 1000u > x10_st.lock_max)
            x10_st.lock_max = (uint32_t)(l1 / 1000u);
        x10_tick();
        x10_notes_take();
        if (shed_req) {
            shed_req = 0;
            shed_voice();
        }
        audio_block(o, CTL);
        pthread_mutex_unlock(&x10_irq_mx);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t v = o[i] >> OUT_SHIFT;
            if (v > (int32_t)x10_st.peak)
                x10_st.peak = (uint32_t)v;
            *out++ = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
    }
    x10_audio_ns = x10_ns();
    us = (uint32_t)((x10_audio_ns - t0) / 1000u);
    {   /* time on the processor against time gone by: somebody else had it */
        struct timespec c;
        static uint64_t was;
        uint64_t cpu = 0;
        if (!clock_gettime(CLOCK_THREAD_CPUTIME_ID, &c))
            cpu = (uint64_t)c.tv_sec * 1000000000ull + (uint64_t)c.tv_nsec;
        if (cpu && was && cpu >= was && us > (uint32_t)((cpu - was) / 1000u) && us - (uint32_t)((cpu - was) / 1000u) > x10_st.off_max)
            x10_st.off_max = us - (uint32_t)((cpu - was) / 1000u);
        was = cpu;
    }
    over = (uint8_t)(over << 1 | (us * 100u > budget * 85u));
    if ((over & 3u) == 3u)                       /* as audio.c: two in a row too close to the deadline, a voice goes */
        shed_req = 1;
    song.cpu_q8 = (song.cpu_q8 * 15u + us * 256u / budget) / 16u;
    x10_st.renders++;
    x10_st.us_sum += us;
    x10_st.frames += frames;
    if (us > x10_st.us_max)
        x10_st.us_max = us;
    if (us > budget)
        x10_st.over++;
}
void x10_get_stats(x10_stats_t *s, int reset)
{
    *s = x10_st;
    s->cpu_pct = song.cpu_q8 * 100u / 256u;
    s->ghosts = x10_ghosts;
    s->ghost_off = x10_ghost_off;
    s->ui_frames = felucca_dbg.ui_frames;
    s->map_us = x10_st.map_us;
    if (reset)
        memset(&x10_st, 0, sizeof x10_st);
}

/* --------------------------------------------------------- the screen --- */
uint16_t x10_front[X10_W * X10_H];               /* what the window shows */
static pthread_mutex_t x10_pr_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t x10_pr_cv = PTHREAD_COND_INITIALIZER;
static int x10_pr0 = X10_H, x10_pr1;
static void x10_present(void)
{
    int a = x10_dy0, b = x10_dy1;
    const uint16_t *src = x10_fb;
    static uint32_t drawn = 0xFFFFFFFFu;         /* the map in x10_map */
    uint32_t want = x10_blue_map ? MAP_BLUE : x10_legend ? (x10_pads() ? MAP_PADS : MAP_PIANO) : MAP_NONE;
    if (want != x10_map_on || (want && (want | x10_map_sig(want) << 4) != drawn)) {
        x10_map_on = (uint8_t)want;
        if (want && (want | x10_map_sig(want) << 4) != drawn) {
            drawn = want | x10_map_sig(want) << 4;
            x10_map_draw(want);
        }
        if (want == MAP_BLUE) {
            x10_st.map_us = (uint32_t)((x10_ns() - x10_blue_ns) / 1000u);
        }
        a = 0, b = X10_H;
    } else if (x10_map_on) {
        return;
    }
    if (x10_map_on)
        src = x10_map;
    if (a >= b)
        return;
    x10_dy0 = X10_H, x10_dy1 = 0;
    pthread_mutex_lock(&x10_pr_mx);
    memcpy(x10_front + a * X10_W, src + a * X10_W, (size_t)(b - a) * X10_W * 2u);
    if (a < x10_pr0) x10_pr0 = a;
    if (b > x10_pr1) x10_pr1 = b;
    pthread_cond_signal(&x10_pr_cv);
    pthread_mutex_unlock(&x10_pr_mx);
}
static void x10_until(struct timespec *t, uint32_t ms)
{
    struct timeval now;
    gettimeofday(&now, 0);
    t->tv_sec = now.tv_sec + (time_t)(ms / 1000u);
    t->tv_nsec = now.tv_usec * 1000 + (long)(ms % 1000u) * 1000000L;
    if (t->tv_nsec >= 1000000000L)
        t->tv_sec++, t->tv_nsec -= 1000000000L;
}
int x10_wait_frame(int ms)                       /* rows changed: first << 16 | end; -1: none in that time */
{
    int r = -1;
    pthread_mutex_lock(&x10_pr_mx);
    if (x10_pr0 >= x10_pr1) {
        struct timespec t;
        x10_until(&t, (uint32_t)ms);
        pthread_cond_timedwait(&x10_pr_cv, &x10_pr_mx, &t);
    }
    if (x10_pr0 < x10_pr1) {
        r = x10_pr0 << 16 | x10_pr1;
        x10_pr0 = X10_H, x10_pr1 = 0;
    }
    pthread_mutex_unlock(&x10_pr_mx);
    return r;
}
void x10_redraw(void)                            /* a new window: all of it again */
{
    pthread_mutex_lock(&x10_pr_mx);
    x10_pr0 = 0, x10_pr1 = X10_H;
    pthread_cond_signal(&x10_pr_cv);
    pthread_mutex_unlock(&x10_pr_mx);
}

/* ------------------------------------------------------ the main loop --- */
static volatile int x10_paused, x10_parked, x10_stop;
static void x10_quit(void) { x10_stop = 1; }
static void x10_clock_alone(void)                /* no audio running: the ms count goes on */
{
    if (x10_ns() - x10_audio_ns > 40000000ull && pthread_mutex_trylock(&x10_irq_mx) == 0) {
        x10_tick();
        pthread_mutex_unlock(&x10_irq_mx);
    }
}
static void x10_delay_ms(uint32_t ms)
{
    x10_present();
    while (ms) {
        uint32_t k = ms > 5u ? 5u : ms;
        usleep(k * 1000u);
        x10_clock_alone();
        ms -= k;
    }
}
/* fm1_main feeds the watchdog once a frame (new_frame), then runs ui_input, draws, and calls ui_input over and over
 * until 15 ms are gone. Each ui_input begins by taking the button edges: the first one of a frame goes straight on,
 * the ones after it are the FM-1's idle time, where the phone shows the picture, writes the flash file and sleeps
 * until somebody touches something */
static void x10_main_poll(int new_frame)
{
    static uint32_t polls;
    static uint64_t last;
    static uint8_t booted;
    if (new_frame) {
        if (!booted && x10_audio_on) {           /* a phone never played on: track 2, a Rhodes. SLOOP starts on track 1, */
            booted = 1;                          /* an 808 bass, and a phone's speaker plays next to nothing of it */
            if (!autosave_hash)
                song.sel = 1;
            knob_accel_off = 1;                  /* (up to 16 values a click on a fast turn: a finger is not an encoder; */
        }                                        /* the touch screen has its own, x10_input.h) */
        if (x10_track_req) {                     /* a track picked by its number */
            uint32_t n = x10_track_req - 1u;
            x10_track_req = 0;
            if (!ft_on && !ui.menu && n < NTRK && n != song.sel)
                track_select(n);
        }
        while (x10_paused || x10_stop) {
            if (!x10_parked) {
                persist_flush_now();             /* the project as it is, before the phone may end us */
                x10_flash_sync(1);
                x10_cfg(1);
                x10_parked = 1;
            }
            if (x10_stop)
                pthread_exit(0);
            usleep(20000);
        }
        x10_parked = 0;
        if (polls < 2u && x10_ns() - last < 2000000ull) {   /* (HARDWARE CALIBRATION: a loop of its own) */
            x10_present();
            usleep(3000);
            x10_clock_alone();
        }
        polls = 0;
        last = x10_ns();
        return;
    }
    if (polls++ == 0u)
        return;
    if (polls == 2u) {
        x10_strip_draw();
        x10_present();
        x10_flash_sync(0);
    }
    x10_clock_alone();
    pthread_mutex_lock(&x10_in_mx);
    if (!fm1_in.pressed && !fm1_in.released && !x10_btn_late) {
        struct timespec t;
        x10_until(&t, 6);
        pthread_cond_timedwait(&x10_in_cv, &x10_in_mx, &t);
    }
    pthread_mutex_unlock(&x10_in_mx);
}
static void *x10_main_thread(void *a)
{
    (void)a;
    fm1_main();
    return 0;
}

/* ------------------------------------------------- the port's own API --- */
int x10_start(const char *dir)
{
    static int started;
    pthread_t t;
    pthread_attr_t at;
    if (started)
        return 0;
    started = 1;
    snprintf(x10_dir, sizeof x10_dir, "%s", dir);
    x10_flash_open();
    x10_cfg(0);
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 256 * 1024);
    return pthread_create(&t, &at, x10_main_thread, 0);
}
void x10_pause(int on)
{
    uint32_t i;
    if (on) {
        x10_keys_release();
        if (song.playing)
            transport_req = 2;
    }
    x10_paused = on;
    for (i = 0; on && i < 100u && !x10_parked; i++)      /* (the project is saved when this returns) */
        usleep(10000);
}
int x10_ev_key(int code, int down, int batch) { return x10_key((uint32_t)code, down, batch); }
void x10_ev_keys_end(void) { x10_keys_end(); }
void x10_ev_release(void) { x10_keys_release(); }
void x10_ev_touch(int action, int x, int y) { x10_touch(action, x, y); }
void x10_ev_battery(int pct) { x10_batt = 520 + pct * 9 / 10; }
int x10_beat_led(void) { return play_led(); }
void x10_rec_latency(uint32_t n) { x10_rec_lat = n > 22050u ? 22050u : n; }
void x10_debug_state(char *b, int n)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    uint32_t i, k = 0;
    b[0] = 0;
    k += (uint32_t)snprintf(b + k, (size_t)n - k, "notes[");
    for (i = 0; i < 27u; i++)
        if ((fm1_in.notes >> i) & 1u)
            k += (uint32_t)snprintf(b + k, (size_t)n - k, " %s%u", NN[(53u + i) % 12u], (53u + i) / 12u - 1u);
    k += (uint32_t)snprintf(b + k, (size_t)n - k, " ] btn[");
    for (i = 0; i < NB; i++)
        if ((fm1_in.buttons >> PANEL_DEFAULT.btn[i]) & 1u)
            k += (uint32_t)snprintf(b + k, (size_t)n - k, " %s", B_NAME[i]);
    snprintf(b + k, (size_t)n - k, " ] trk %u bpm %d play %u rec %u cpu %u%% master %d", song.sel + 1u, song.g[G_BPM], song.playing,
             song.rec, song.cpu_q8 * 100u / 256u, (int)x10_master);
}
