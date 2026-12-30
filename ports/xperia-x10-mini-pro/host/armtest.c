/* SPDX-License-Identifier: GPL-3.0-only */
/* SLOOP's sound on the phone's own processor, from a shell (adb push build/armtest /data/local/; adb shell):
 *   armtest golden FIRST LAST STEP   the renders of tests/regress.c, "name hash" as in tests/golden.txt
 *   armtest bench SECONDS            what each engine costs: 8 notes held + drums, % of real time (one core) */
#include "regress_x10.c"                         /* tests/regress.c, its main renamed (build.sh armtest) */
static void jobs_golden(void)
{
    static const char *const MN[4] = {"POLY", "MONO", "LEGATO", "UNISON"};
    static const uint8_t MODE_E[3][2] = {{0, 0}, {1, 1}, {5, 0}};
    char name[64], s[64];
    uint32_t e, pi, i, k;
    for (e = 0; e < NENGINES; e++)
        for (pi = 0; pi < ENGINES[e]->npresets; pi++) {
            job_t *j;
            slug(s, ENGINES[e]->presets[pi].name, sizeof s);
            snprintf(name, sizeof name, "preset/%s/%02u_%s", ENGINES[e]->name, (unsigned)pi, s);
            j = add(J_PRESET, name);
            j->e = (uint8_t)e, j->pi = (uint8_t)pi;
        }
    add(J_DRUMS, "drums/gm_kit");
    for (i = 0; i < 3u; i++)
        for (k = 0; k < 4u; k++) {
            job_t *j;
            snprintf(name, sizeof name, "mode/%s/%s", ENGINES[MODE_E[i][0]]->name, MN[k]);
            j = add(J_MODE, name);
            j->e = MODE_E[i][0], j->pi = MODE_E[i][1], j->arg = (uint8_t)k;
        }
    add(J_SONG, "song/4track_mix");
}
static double bench(uint32_t e, uint32_t pi, uint32_t notes, int drums_on, double secs)
{
    static const uint8_t NOTES[8] = {48, 52, 55, 59, 60, 64, 67, 71};
    int32_t o[2 * CTL];
    uint32_t i, k, n = (uint32_t)(secs * FS) / CTL, settle = FS / 4u / CTL;
    uint64_t t0 = 0;
    host_tracks_init();
    host_preset(&trk[0], e, pi);
    trk[0].p[P_VOICE] = V_POLY, trk[0].p[P_SUS] = 127, trk[0].p[P_AMODE] = 0;
    for (i = 0; i < notes; i++)
        trk_note_on(&trk[0], NOTES[i], 100);
    for (k = 0; k < n + settle; k++) {
        if (k == settle)
            t0 = now_ns();
        if (drums_on && (k * CTL) % (FS / 8u) < CTL)
            drum_on((k * CTL) % (FS / 2u) < CTL ? 36u : 42u, 100u);
        mix_block(o, CTL);
    }
    return (double)(now_ns() - t0) / ((double)n * CTL / FS * 1e9) * 100.0;
}
int main(int argc, char **argv)
{
    uint32_t i;
    if (argc >= 5 && !strcmp(argv[1], "golden")) {
        uint32_t a = (uint32_t)atoi(argv[2]), b = (uint32_t)atoi(argv[3]), st = (uint32_t)atoi(argv[4]);
        jobs_golden();
        for (i = a; i < nj && i <= b; i += st) {
            run_jobs(&J[i], 1, 1);
            printf("%s %016llx%s\n", J[i].name, (unsigned long long)J[i].r.hash, J[i].crashed ? " CRASHED" : "");
            fflush(stdout);
        }
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "bench")) {
        double secs = atof(argv[2]);
        uint32_t e;
        for (e = 0; e <= NENGINES; e++) {
            pid_t p;
            fflush(stdout);
            if (!(p = fork())) {                 /* (each from power-on) */
                if (e == NENGINES)
                    printf("%-8s nothing playing %5.1f %%\n", "-", bench(0, 0, 0, 0, secs));
                else
                    printf("%-8s %-14s 1 note %5.1f %%   4 notes %5.1f %%   8 notes + drums %5.1f %%\n", ENGINES[e]->name,
                           ENGINES[e]->presets[0].name, bench(e, 0, 1, 0, secs), bench(e, 0, 4, 0, secs), bench(e, 0, 8, 1, secs));
                fflush(stdout);
                _exit(0);
            }
            waitpid(p, 0, 0);
        }
        return 0;
    }
    return 1;
}
