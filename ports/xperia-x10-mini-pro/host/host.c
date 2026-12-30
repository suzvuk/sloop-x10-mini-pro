/* SPDX-License-Identifier: GPL-3.0-only */
/* The port on a computer, driven by a script on stdin, for looking and listening without a phone:
 *   d CODE / u CODE    a key down / up (Linux key code, as the phone's keyboard sends)
 *   b CODE CODE ..     keys down in one scan of the matrix
 *   t ACTION X Y       touch
 *   w MS               let it run
 *   s FILE             the screen as PPM
 *   ? TEXT             print the state: notes, buttons
 * usage: host DIR OUT.wav < script. The audio is rendered in real time, 256 frames a time. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include "x10_port.h"
void x10_debug_state(char *b, int n);
static FILE *wav;
static volatile int stop;
static uint32_t total;
static uint64_t ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec; }
static void *audio(void *a)
{
    int16_t o[512];
    uint64_t next = ns();
    (void)a;
    while (!stop) {
        x10_render(o, 256);
        fwrite(o, 4, 256, wav);
        total += 256;
        next += 256ull * 1000000000ull / 44100ull;
        while (ns() < next)
            usleep(300);
    }
    return 0;
}
static void hdr(void)
{
    uint32_t v; uint16_t h;
    fseek(wav, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, wav); v = 36 + total * 4; fwrite(&v, 4, 1, wav);
    fwrite("WAVEfmt ", 1, 8, wav); v = 16; fwrite(&v, 4, 1, wav);
    h = 1; fwrite(&h, 2, 1, wav); h = 2; fwrite(&h, 2, 1, wav);
    v = 44100; fwrite(&v, 4, 1, wav); v *= 4; fwrite(&v, 4, 1, wav);
    h = 4; fwrite(&h, 2, 1, wav); h = 16; fwrite(&h, 2, 1, wav);
    fwrite("data", 1, 4, wav); v = total * 4; fwrite(&v, 4, 1, wav);
}
int main(int argc, char **argv)
{
    char l[256];
    pthread_t t;
    if (argc < 3 || !(wav = fopen(argv[2], "wb+")))
        return 1;
    hdr();
    x10_start(argv[1]);
    pthread_create(&t, 0, audio, 0);
    while (fgets(l, sizeof l, stdin)) {
        int a, b, c, n, at = 1;
        l[strcspn(l, "\n")] = 0;
        switch (l[0]) {
        case 'd': while (sscanf(l + at, "%d%n", &a, &n) == 1) x10_ev_key(a, 1, 0), at += n; break;
        case 'u': while (sscanf(l + at, "%d%n", &a, &n) == 1) x10_ev_key(a, 0, 0), at += n; break;
        case 'b': while (sscanf(l + at, "%d%n", &a, &n) == 1) x10_ev_key(a, 1, 1), at += n; x10_ev_keys_end(); break;
        case 't': if (sscanf(l + 1, "%d %d %d", &a, &b, &c) == 3) x10_ev_touch(a, b, c); break;
        case 'w': usleep((unsigned)atoi(l + 1) * 1000u); break;
        case 'p': x10_pause(1); break;
        case 's': {
            FILE *f = fopen(l + 2, "wb");
            if (!f) break;
            fprintf(f, "P6\n320 240\n255\n");
            for (a = 0; a < 320 * 240; a++) {
                uint16_t p = x10_front[a];
                uint8_t q[3] = {(uint8_t)((p >> 11) * 255 / 31), (uint8_t)(((p >> 5) & 63) * 255 / 63), (uint8_t)((p & 31) * 255 / 31)};
                fwrite(q, 1, 3, f);
            }
            fclose(f);
            break;
        }
        case '?': { char s[256]; x10_debug_state(s, sizeof s); printf("%-34s %s\n", l + 2, s); break; }
        }
    }
    stop = 1;
    pthread_join(t, 0);
    x10_pause(1);
    hdr();
    fclose(wav);
    { x10_stats_t s; x10_get_stats(&s, 0); printf("renders %u, over %u, ui frames %u, phantoms muted %u\n", s.renders, s.over, s.ui_frames, s.ghosts); }
    return 0;
}
