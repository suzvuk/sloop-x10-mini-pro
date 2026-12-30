/* SPDX-License-Identifier: GPL-3.0-only */
/* The phantom filter (src/x10_input.h) against the phone's own matrix, without diodes, as its driver reports it: every
 * triad, inversion and seventh of the 27 keys, struck together and one key after another in every order, and layer
 * buttons held with one or two keys. Counts what comes out other than what was pressed. */
#include "../src/x10_port.c"
static uint32_t held;                            /* fingers: bit per X10_KEYS index */
static uint8_t seen[7];                          /* the matrix as last reported */
static void scan(void)                           /* close the phantoms, report the changes in the driver's order */
{
    uint8_t m[7] = {0};
    uint32_t i, r, q, c, again;
    for (i = 0; i < X10_NKEYS; i++)
        if ((i < 32u ? held >> i & 1u : 0u))
            m[X10_KEYS[i].row] |= (uint8_t)(1u << X10_KEYS[i].col);
    extern uint32_t held2;
    for (i = 32; i < X10_NKEYS; i++)
        if (held2 >> (i - 32u) & 1u)
            m[X10_KEYS[i].row] |= (uint8_t)(1u << X10_KEYS[i].col);
    do
        for (again = 0, r = 0; r < 7u; r++)
            for (q = 0; q < 7u; q++)
                if (r != q && (m[r] & m[q]) && m[r] != (m[r] | m[q]))
                    m[r] |= m[q], again = 1;
    while (again);
    for (r = 0; r < 7u; r++)
        for (c = 0; c < 7u; c++)
            if ((m[r] ^ seen[r]) >> c & 1u) {
                int k = xk_at(r, c);
                if (k >= 0)
                    x10_key(X10_KEYS[k].code, m[r] >> c & 1u, 1);
            }
    memcpy(seen, m, sizeof seen);
    x10_keys_end();
}
uint32_t held2;
static void finger(int k, int on)
{
    if (k < 32) held = on ? held | 1u << k : held & ~(1u << k);
    else held2 = on ? held2 | 1u << (k - 32) : held2 & ~(1u << (k - 32));
}
static int key_of(int note, int pads) { uint32_t i; for (i = 0; i < X10_NKEYS; i++) if ((pads ? X10_KEYS[i].pad : X10_KEYS[i].piano) == note) return (int)i; return -1; }
static int key_fn(int type, int val) { uint32_t i; for (i = 0; i < X10_NKEYS; i++) if (X10_KEYS[i].fn.type == type && X10_KEYS[i].fn.val == val) return (int)i; return -1; }
static uint32_t drain(void) { while (x10_nq_r != x10_nq_w) x10_notes_take(); return fm1_in.notes; }
static uint32_t btns(void)                       /* (as fm1_input_edges, without its wait) */
{
    fm1_in.pressed = 0;
    fm1_in.buttons &= ~x10_btn_late;
    x10_btn_late = 0;
    return fm1_in.buttons;
}
static int run_case(const int *k, int n, int together, uint32_t want_n, uint32_t want_b)
{
    int i, ok;
    for (i = 0; i < n; i++) {
        finger(k[i], 1);
        if (!together) scan();
    }
    scan();
    ok = drain() == want_n && btns() == want_b;
    for (i = 0; i < n; i++) finger(k[i], 0);
    scan();
    if (drain() || btns()) printf("STUCK after release\n"), exit(1);
    btns();
    return ok;
}
int main(void)
{
    static const int Q[13][4] = {{0,4,7,-1},{0,3,7,-1},{0,3,6,-1},{0,5,7,-1},{0,2,7,-1},{0,3,8,-1},{0,5,9,-1},{0,4,9,-1},{0,5,8,-1},{0,4,7,11},{0,3,7,10},{0,4,7,10},{0,4,8,-1}};
    static const char *const QN[13] = {"maj","min","dim","sus4","sus2","maj/1","maj/2","min/1","min/2","maj7","min7","dom7","aug"};
    int q, r, i, j, n, all = 0, bad = 0, bad3 = 0, all3 = 0, b;
    const uint8_t lay[7] = {B_FX, B_EDIT, B_SEQ, B_ARP, B_SCL, B_GLO, B_SAVE};
    for (q = 0; q < 13; q++) {
        int qb = 0, qa = 0;
        for (r = 0; r < 27; r++) {
            int k[4]; uint32_t want = 0;
            for (n = 0; n < 4 && Q[q][n] >= 0; n++) { if (r + Q[q][n] > 26 || (k[n] = key_of(r + Q[q][n], 0)) < 0) break; want |= 1u << (r + Q[q][n]); }
            if (n < 3 || (n < 4 && Q[q][n] >= 0)) continue;
            for (i = 0; i < n; i++) for (j = -1; j < n; j++) {   /* together, then each rotation / swap one by one */
                int o[4], t;
                for (t = 0; t < n; t++) o[t] = k[(t + i) % n];
                if (j >= 0) { t = o[0]; o[0] = o[j]; o[j] = t; }
                qa++; if (!run_case(o, n, j < 0, want, 0)) qb++;
            }
        }
        printf("%-6s %4d of %4d right\n", QN[q], qa - qb, qa);
        all += qa, bad += qb; if (Q[q][3] < 0) all3 += qa, bad3 += qb;
    }
    printf("triads %.1f %%, all chords %.1f %% (%d phantoms muted)\n", 100.0 * (all3 - bad3) / all3, 100.0 * (all - bad) / all, x10_ghosts);
    all = bad = 0;
    ly_bit[LY_FX] = 1u << PANEL_DEFAULT.btn[B_FX], ly_bit[LY_STEP] = 1u << PANEL_DEFAULT.btn[B_SEQ];
    ly_bit[LY_ERASE] = 1u << PANEL_DEFAULT.btn[B_EDIT], ly_bit[LY_ROLL] = 1u << PANEL_DEFAULT.btn[B_ARP];
    ly_bit[LY_SCALE] = 1u << PANEL_DEFAULT.btn[B_SCL], ly_bit[LY_MIX] = 1u << PANEL_DEFAULT.btn[B_GLO], ly_bit[LY_SONG] = 1u << PANEL_DEFAULT.btn[B_SAVE];
    for (b = 0; b < 7; b++) for (i = 0; i < 27; i++) for (j = i; j < 27; j++) {   /* BLUE down, the layer tapped, then its keys */
        int blue = key_fn(XK_BLUE, 0), f = key_fn(XK_LAYER, lay[b]), pads, ka, kb;
        uint32_t want = 1u << i | 1u << j, wb = 1u << PANEL_DEFAULT.btn[lay[b]];
        finger(blue, 1); scan(); finger(f, 1); scan(); finger(f, 0); scan();
        pads = x10_pads();
        ka = key_of(i, pads), kb = key_of(j, pads);
        if (ka >= 0 && kb >= 0) {
            all++;
            finger(ka, 1); scan(); finger(kb, 1); scan();
            if (drain() != want || btns() != wb) bad++;
            finger(ka, 0); finger(kb, 0); scan();
        }
        finger(blue, 0); scan();
        if (drain() || btns() || x10_blue || x10_blue_ly) printf("STUCK after a layer\n"), exit(1);
        btns();
    }
    printf("BLUE holding a layer, 1 or 2 of its keys: %d of %d right\n", all - bad, all);
    for (all = bad = 0, i = 0; i < 27; i++) for (j = i; j < 27; j++) {        /* and nobody touches a function by playing */
        int ka = key_of(i, 0), kb = key_of(j, 0), s;
        for (s = 0; s < (int)X10_NKEYS; s++) {   /* a silent key brushed along with two notes */
            if (ka < 0 || kb < 0 || X10_KEYS[s].piano >= 0 || X10_KEYS[s].own.type != XK_NONE || X10_KEYS[s].gx > 9u) continue;
            finger(ka, 1); finger(kb, 1); scan(); finger(s, 1); scan();
            all++;
            if (btns() || x10_blue || x10_track_req) bad++;
            finger(ka, 0); finger(kb, 0); finger(s, 0); scan(); drain(); btns();
        }
    }
    printf("two notes and a silent key brushed: a function set off %d times of %d\n", bad, all);
    printf("filter still on: %s\n", x10_ghost_off ? "NO" : "yes");
    return 0;
}
