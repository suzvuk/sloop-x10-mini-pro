/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
typedef struct {
    uint32_t renders, us_sum, us_max, over, frames, cpu_pct, ghosts, ghost_off, ui_frames, peak, lock_max, off_max, map_us;
} x10_stats_t;
int x10_start(const char *dir);                  /* power on; dir: where the flash file lives */
void x10_pause(int on);                          /* on: saves, then the main loop waits */
void x10_render(int16_t *out, uint32_t frames);  /* stereo, 44.1 kHz; frames a multiple of 32 */
void x10_get_stats(x10_stats_t *s, int reset);
extern uint16_t x10_front[320 * 240];            /* RGB565 */
int x10_wait_frame(int ms);
void x10_redraw(void);
int x10_ev_key(int code, int down, int batch);
void x10_ev_keys_end(void);
void x10_ev_release(void);
void x10_ev_touch(int action, int x, int y);
void x10_ev_battery(int pct);
int x10_beat_led(void);
void x10_rec_latency(uint32_t samples);          /* key to ear, for recording over the song */
