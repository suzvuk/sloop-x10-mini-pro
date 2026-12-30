/* SPDX-License-Identifier: GPL-3.0-only */
/* Recording over a late sound path (patch_seq.py): somebody plays along with what they hear, DELAY samples behind the
 * sequencer, a little early or late, and holds the notes. Every note must land on the step it was played to, tied as
 * long as it was held. Also a drum roll, which comes from the grid and must stay on it. */
#include "../src/x10_port.c"
static int16_t out[64];
static uint64_t where(void) { return ((uint64_t)clk_beat * BEAT_U + clk_pos) / (uint32_t)song.g[G_BPM]; }
static void blk(void) { x10_render(out, CTL); }
static void to(uint64_t s) { while (where() < s) blk(); }
static void key(int code, int on) { x10_ev_key(code, on, 1); x10_ev_keys_end(); }
static int one(uint32_t bpm, uint32_t div, uint32_t delay, int32_t off_ms, uint32_t trk_i, uint32_t hold)
{
    track_t *t = &trk[trk_i];
    static const uint8_t AT[4] = {2, 5, 9, 13};
    uint32_t i, k, bad = 0, step;
    song.g[G_BPM] = (int16_t)bpm;
    t->p[P_SDIV] = (int16_t)div;
    t->p[P_VOICE] = V_POLY;
    track_defaults_steps(t);
    t->p[P_SDIV] = (int16_t)div;
    t->seq_active = 0;
    song.sel = (uint8_t)trk_i;
    x10_rec_latency(delay);
    step = div_samples(div);
    song.rec = (uint8_t)(1u << trk_i);
    transport_req = 1;
    blk(); blk();
    song.rec = (uint8_t)(1u << trk_i);
    for (i = 0; i < 4u; i++) {
        uint64_t at = (uint64_t)AT[i] * step + delay + (int64_t)off_ms * 441 / 10;
        to(at);
        key(30, 1);
        to(at + (uint64_t)hold * step - step / 4u);      /* held for `hold` steps, let go in the last of them */
        key(30, 0);
    }
    to(17ull * step + delay);
    for (i = 0; i < 16u; i++) {
        uint32_t want = 0, got;                  /* 1 the note starts here, 2 it goes on */
        for (k = 0; k < 4u; k++)
            want = i == AT[k] ? 1u : i > AT[k] && i < AT[k] + hold && !is_drum(t) ? 2u : want;
        got = is_drum(t) ? (dstep_mask(&t->dstep[i]) ? 1u : 0u)
            : t->step[i].time == ST_TIE ? 2u : t->step[i].time == ST_NOTE && t->step[i].n ? 1u : 0u;
        bad += want != got;
    }
    song.rec = 0;
    transport_req = 2;
    blk(); blk();
    if (bad) {
        printf("bpm %u div %u delay %u off %d ms trk %u hold %u: ", bpm, div, delay, off_ms, trk_i + 1u, hold);
        for (i = 0; i < 16u; i++)
            putchar(is_drum(t) ? (dstep_mask(&t->dstep[i]) ? 'N' : '.') : t->step[i].time == ST_TIE ? '-' : t->step[i].n ? 'N' : '.');
        putchar('\n');
    }
    return bad != 0;
}
int main(void)
{
    static const uint32_t BPM[4] = {70, 90, 120, 150}, DLY[4] = {512, 4000, 7900, 11000};
    static const int32_t OFF[3] = {-25, 0, 25};
    uint32_t a, b, c, d, h, n = 0, bad = 0, i;
    char dir[] = "/tmp/x10recXXXXXX";
    x10_start(mkdtemp(dir));
    while (!x10_audio_on) usleep(1000);
    usleep(1100000);                             /* (the logo) */
    x10_paused = 1;                              /* the main loop out of the way */
    while (!x10_parked) usleep(1000);
    for (a = 0; a < 4u; a++) for (b = 0; b < 4u; b++) for (c = 0; c < 3u; c++) for (d = 1; d < 4u; d += 2u) for (h = 1; h < 4u; h++) {
        if (d == 3u && h > 1u) continue;         /* (drums: hits) */
        n++, bad += one(BPM[a], 2, DLY[b], OFF[c], d, h);        /* 1/16 */
    }
    printf("%u of %u recordings right\n", n - bad, n);
    /* a roll on the drums: ARP held + a key, from the grid */
    song.g[G_BPM] = 90; song.sel = TRK_DRUM; track_defaults_steps(TDRUM); x10_rec_latency(7900);
    transport_req = 1; song.rec = 8; blk(); blk(); song.rec = 8;
    fm1_in.buttons |= ly_bit[LY_ROLL];
    to(7350ull * 4u - 2000u); key(30, 1); to(7350ull * 8u - 2000u); key(30, 0); to(7350ull * 10u);
    printf("a roll over steps 5-8:  ");
    for (i = 0; i < 16u; i++) putchar(dstep_mask(&TDRUM->dstep[i]) ? 'N' : '.');
    putchar('\n');
    return bad != 0;
}
