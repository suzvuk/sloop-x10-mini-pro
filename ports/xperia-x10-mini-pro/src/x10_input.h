/* SPDX-License-Identifier: GPL-3.0-only */
/* The phone's keyboard and touch screen as the FM-1's 27 keys, 14 buttons and 7 knobs.
 *
 * Held sideways with the keyboard out. The letters are keys to play, and only that:
 *
 *   Q    W    E    R    T    Y    U    I    O    P
 *   -    C#4  D#4  -    F#4  G#4  A#4  -    C#5  D#5         black keys, with a piano's gaps
 *   A    S    D    F    G    H    J    K    L    DEL
 *   C4   D4   E4   F4   G4   A4   B4   C5   D5   -           white keys
 *   Z    X    C    V    B    N    M    ,    .    ENTER
 *   F3   G3   A3   B3   E5   F5   G5   -    -    PLAY        the white keys below and above those
 *   BLUE SHFT ?!   <    [  SPACE  ]    >    '    SYM         silent, but for BLUE
 *
 *   VOLUME = OCT- (left) OCT+ (right)   CAMERA = REC   MENU = HOME   BACK = the map of the keys
 *
 * Where the FM-1's white keys are 16 of something (drum sounds, steps, effects, the mix, song sections) the letters are
 * two rows of eight, Q..I 1-8 and A..K 9-16, and the row below has the black keys: x10_pads().
 *
 * BLUE held: the FM-1's buttons, its panel's two rows on Q..Y and A..H, and a few short cuts (FN below). A layer button
 * (FX SEL EDIT GLO SAVE ARP SEQ) stays pressed for as long as BLUE does, so one thumb holds the layer and the other plays
 * it; let go at once, it was a tap and its page opens.
 *
 * The keyboard is a 7 x 7 matrix (Sony Ericsson's kernel, board-mimmi-keypad.c) read without diodes, and its driver lets
 * phantoms through: three keys on three corners of a rectangle close the fourth. xk_flush() below finds them. */

enum { XK_NONE, XK_NOTE, XK_BTN, XK_LAYER, XK_TRACK, XK_KNOB, XK_LEGEND, XK_BLUE };
typedef struct { uint8_t type, val; } x10_role_t;
typedef struct {
    uint8_t code;                /* Linux key code (KeyEvent.getScanCode) */
    uint8_t row, col;            /* its place in the matrix: driven row, read column */
    int8_t piano, pad;           /* note key 0 (F3) .. 26 (G5) it plays, and as a pad; -1 silent */
    x10_role_t own, fn;          /* what it does by itself (no note), and with BLUE */
    uint8_t gx, gy;              /* its place on the phone: column 0..9, row 0..3 (0xFF: not on the keyboard) */
    const char *cap;             /* what is printed on it */
} x10_key_t;
#define NO {XK_NONE, 0}
#define B(b) {XK_BTN, b}
#define LY(b) {XK_LAYER, b}
#define TR(n) {XK_TRACK, n}
#define KN(z, up) {XK_KNOB, (z) << 1 | (up)}         /* a strip knob (TZ_*), one click */
enum { TZ_PRESET, TZ_TRACK, TZ_SELECT, TZ_MASTER, TZ_KEYS, TZ_K1, TZ_COUNT = TZ_K1 + 4 };
static const x10_key_t X10_KEYS[] = {
    {16, 1, 5, -1, 0, NO, LY(B_FX), 0, 0, "Q"}, {17, 2, 5, 8, 2, NO, LY(B_SCL), 1, 0, "W"},
    {18, 1, 4, 10, 4, NO, B(B_ENV), 2, 0, "E"}, {19, 1, 3, -1, 6, NO, B(B_LFO), 3, 0, "R"},
    {20, 2, 3, 13, 7, NO, LY(B_EDIT), 4, 0, "T"}, {21, 1, 2, 15, 9, NO, LY(B_GLO), 5, 0, "Y"},
    {22, 1, 1, 17, 11, NO, TR(0), 6, 0, "U"}, {23, 2, 1, -1, 12, NO, TR(1), 7, 0, "I"},
    {24, 1, 0, 20, 22, NO, TR(2), 8, 0, "O"}, {25, 2, 0, 22, 25, NO, TR(3), 9, 0, "P"},
    {30, 3, 5, 7, 14, NO, B(B_HOME), 0, 1, "A"}, {31, 3, 4, 9, 16, NO, LY(B_SAVE), 1, 1, "S"},
    {32, 2, 4, 11, 18, NO, LY(B_ARP), 2, 1, "D"}, {33, 3, 3, 12, 19, NO, LY(B_SEQ), 3, 1, "F"},
    {34, 3, 2, 14, 21, NO, B(B_PLAY), 4, 1, "G"}, {35, 2, 2, 16, 23, NO, B(B_REC), 5, 1, "H"},
    {36, 3, 1, 18, 24, NO, KN(TZ_PRESET, 0), 6, 1, "J"}, {37, 4, 1, 19, 26, NO, KN(TZ_PRESET, 1), 7, 1, "K"},
    {38, 3, 0, 21, -1, NO, NO, 8, 1, "L"}, {14, 5, 1, -1, -1, NO, NO, 9, 1, "DEL"},
    {44, 5, 5, 0, 1, NO, B(B_OCTDN), 0, 2, "Z"}, {45, 5, 4, 2, 3, NO, B(B_OCTUP), 1, 2, "X"},
    {46, 4, 4, 4, 5, NO, NO, 2, 2, "C"}, {47, 4, 3, 6, 8, NO, NO, 3, 2, "V"}, {48, 5, 3, 23, 10, NO, NO, 4, 2, "B"},
    {49, 5, 2, 24, 13, NO, KN(TZ_SELECT, 0), 5, 2, "N"}, {50, 4, 2, 26, 15, NO, KN(TZ_SELECT, 1), 6, 2, "M"},
    {51, 6, 3, -1, 17, NO, NO, 7, 2, ","}, {52, 6, 4, -1, 20, NO, NO, 8, 2, "."}, {28, 5, 0, -1, -1, B(B_PLAY), B(B_PLAY), 9, 2, "RET"},
    {56, 1, 6, -1, -1, {XK_BLUE, 0}, {XK_BLUE, 0}, 0, 3, ""}, {42, 6, 1, -1, -1, NO, NO, 1, 3, ""}, {214, 0, 6, -1, -1, NO, NO, 2, 3, ""},
    {105, 6, 5, -1, -1, NO, NO, 3, 3, ""}, {57, 3, 6, -1, -1, NO, NO, 4, 3, ""}, {15, 0, 5, -1, -1, NO, NO, 5, 3, ""},   /* (SPACE: two contacts) */
    {106, 2, 6, -1, -1, NO, NO, 7, 3, ""}, {40, 4, 6, -1, -1, NO, NO, 8, 3, ""}, {216, 5, 6, -1, -1, NO, NO, 9, 3, ""},
    /* sideways the rocker's upper end is on the left: left is OCT-, as on the FM-1 */
    {115, 6, 6, -1, -1, B(B_OCTDN), B(B_OCTDN), 0xFF, 0, "VOL"}, {114, 6, 2, -1, -1, B(B_OCTUP), B(B_OCTUP), 0xFF, 0, "VOL"},
    {212, 0, 1, -1, -1, B(B_REC), B(B_REC), 0xFF, 0, "CAM"}, {85, 0, 0, -1, -1, NO, NO, 0xFF, 0, "CAM"},
    {139, 4, 5, -1, -1, B(B_HOME), B(B_HOME), 0xFF, 0, "MENU"}, {102, 4, 0, -1, -1, NO, NO, 0xFF, 0, "HOME"},
    {158, 6, 0, -1, -1, {XK_LEGEND, 0}, {XK_LEGEND, 0}, 0xFF, 0, "BACK"},
};
#undef NO
#undef B
#undef LY
#undef TR
#undef KN
#define X10_NKEYS (sizeof X10_KEYS / sizeof X10_KEYS[0])

static uint8_t x10_blue;                         /* BLUE is down */
static uint8_t x10_blue_ly;                      /* the layer button it holds: B_* + 1, 0 none */
static uint64_t x10_blue_ns;                     /* when BLUE went down (timing in the log) */
static volatile int x10_blue_map;                /* its map covers the screen: until a function is picked */
static volatile uint32_t x10_track_req;          /* a track picked (1..4), for the main loop */
/* the letters as 16 pads and not as a piano: where the FM-1's white keys are 16 of something, not pitches */
static int x10_pads(void)
{
    switch (layer_now()) {
    case LY_FX: case LY_STEP: case LY_MIX: case LY_SONG: return 1;
    case LY_SCALE: return 0;                     /* (the key of the song: a pitch) */
    default: return song.sel == TRK_DRUM;        /* (drum sounds; rolls and erasing: as the track) */
    }
}
static x10_role_t xk_role(uint32_t i, int fn, int pads)
{
    const x10_key_t *k = &X10_KEYS[i];
    x10_role_t r = k->own;
    int32_t n = pads ? k->pad : k->piano;
    if (fn)
        return k->fn;
    if (n >= 0)
        r.type = XK_NOTE, r.val = (uint8_t)n;
    return r;
}
static x10_role_t xk_as[X10_NKEYS];              /* what the key was when it went down: it is let go as that */

static uint8_t xk_down[X10_NKEYS];               /* the contact is closed */
static uint8_t xk_mute[X10_NKEYS];               /* closed, but a phantom: it plays nothing */
static uint8_t xk_on[X10_NKEYS];                 /* it has been passed on as pressed */
static uint8_t xk_new[X10_NKEYS];                /* closed in the batch being gathered */
static uint32_t xk_nnew;
static uint64_t xk_new_ns;
static uint8_t x10_ghost_off;                    /* this keyboard has diodes after all: no filter */
static uint32_t x10_ghost_no;                    /* times three corners closed and the fourth did not */
static uint32_t x10_ghosts;                      /* phantoms muted (statistics) */
static volatile int x10_legend;                  /* the keyboard map covers the screen */
static uint8_t x10_noteref[27], x10_btnref[14];  /* keys holding each note / button (the space bar, HOME: two) */

/* note keys on their way to the audio: every press and release in order, at most one change of a key per block of 32
 * samples, so that a tap or a fast repeat between two buffers is never swallowed */
#define X10_NQ 64u
static int8_t x10_nq[X10_NQ];                    /* key + 1 pressed, -(key + 1) released */
static uint32_t x10_nq_w, x10_nq_r;
static void x10_notes_take(void)                 /* the audio thread, before each block */
{
    uint32_t seen = 0;
    if (x10_nq_r == x10_nq_w)
        return;
    pthread_mutex_lock(&x10_in_mx);
    while (x10_nq_r != x10_nq_w) {
        int32_t e = x10_nq[x10_nq_r % X10_NQ];
        uint32_t bit = 1u << ((e < 0 ? -e : e) - 1);
        if (seen & bit)
            break;
        seen |= bit;
        if (e > 0)
            fm1_in.notes |= bit;
        else
            fm1_in.notes &= ~bit;
        x10_nq_r++;
    }
    pthread_mutex_unlock(&x10_in_mx);
}

static int xk_find(uint32_t code)
{
    uint32_t i;
    code = code == 103u ? 105u : code == 108u ? 106u : code;     /* (Android 1.6 calls the arrows up and down) */
    for (i = 0; i < X10_NKEYS; i++)
        if (X10_KEYS[i].code == code)
            return (int)i;
    return -1;
}
static int xk_at(uint32_t row, uint32_t col)
{
    static int8_t map[7][7];
    static uint8_t ready;
    if (!ready) {
        uint32_t i;
        __builtin_memset(map, -1, sizeof map);
        for (i = 0; i < X10_NKEYS; i++)
            map[X10_KEYS[i].row][X10_KEYS[i].col] = (int8_t)i;
        ready = 1;
    }
    return row < 7u && col < 7u ? map[row][col] : -1;
}

static void x10_btn(uint32_t b, int on)           /* one of the FM-1's buttons (x10_in_mx held) */
{
    uint32_t id = PANEL_DEFAULT.btn[b], bit = 1u << id;
    if (on ? x10_btnref[id]++ != 0u : !x10_btnref[id] || --x10_btnref[id] != 0u)
        return;
    if (on)
        fm1_in.pressed |= bit, fm1_in.buttons |= bit, x10_btn_late &= ~bit;
    else
        x10_btn_late |= bit;                     /* (hal: fm1_input_edges lets go of it) */
}
static void x10_turn_in(int zone, int steps);
/* pass key i on to the firmware (x10_in_mx held) */
static void xk_apply(uint32_t i, int on)
{
    x10_role_t r;
    if (xk_on[i] == on)
        return;
    xk_on[i] = (uint8_t)on;
    if (on)
        xk_as[i] = xk_role(i, x10_blue && !x10_blue_ly, x10_pads());
    r = xk_as[i];
    if (on && x10_blue && r.type != XK_NONE && r.type != XK_BLUE)
        x10_blue_map = 0;                        /* picked: what it did shows */
    switch (r.type) {
    case XK_NOTE:
        if (on ? x10_noteref[r.val]++ == 0u : --x10_noteref[r.val] == 0u) {
            if (on)
                fm1_in.notes_pressed |= 1u << r.val;
            x10_nq[x10_nq_w++ % X10_NQ] = (int8_t)(on ? r.val + 1 : -(r.val + 1));
        }
        break;
    case XK_BTN:
        x10_btn(r.val, on);
        break;
    case XK_LAYER:                               /* (BLUE holds it from here on, not this key) */
        if (on && !x10_blue_ly) {
            x10_btn(r.val, 1);
            x10_blue_ly = (uint8_t)(r.val + 1u);
        }
        break;
    case XK_BLUE:
        x10_blue = (uint8_t)on;
        x10_blue_map = on;
        x10_blue_ns = x10_ns();
        if (!on && x10_blue_ly) {
            x10_btn(x10_blue_ly - 1u, 0);
            x10_blue_ly = 0;
        }
        break;
    case XK_TRACK:
        if (on)
            x10_track_req = r.val + 1u;
        break;
    case XK_KNOB:
        if (on)
            x10_turn_in(r.val >> 1, (r.val & 1u) ? 1 : -1);
        break;
    case XK_LEGEND:
        if (on)
            x10_legend = !x10_legend;
        break;
    default:
        break;
    }
}

/* how much a set of keys looks like something somebody meant to press: lower is better */
static int32_t xk_cost(uint32_t without)
{
    static const uint8_t ROUGH[12] = {0, 12, 5, 1, 0, 1, 8, 0, 1, 1, 4, 7};   /* by interval, semitones mod 12 */
    uint8_t note[X10_NKEYS];
    uint32_t i, j, n = 0, nb = 0, lo = 99, hi = 0;
    int32_t c = 0;
    int pads = x10_pads();
    x10_role_t r;
    for (i = 0; i < X10_NKEYS; i++) {
        if (!xk_down[i] || xk_mute[i] || i == without)
            continue;
        r = xk_on[i] ? xk_as[i] : xk_role(i, x10_blue && !x10_blue_ly, pads);
        if (r.type == XK_NOTE)
            note[n++] = r.val;
        else if (r.type == XK_NONE || r.type == XK_LEGEND)
            c += 100;                            /* a silent key, HOME, BACK: never meant */
        else
            nb++;                                /* a button: only if nothing else explains it .. */
    }
    c += (int32_t)nb * (n >= 2u ? 120 : 60);     /* .. and with notes held, sooner a silent key than a function set off */
    for (i = 0; i < n; i++) {
        lo = note[i] < lo ? note[i] : lo;
        hi = note[i] > hi ? note[i] : hi;
        for (j = i + 1u; j < n; j++)
            c += ROUGH[(note[i] > note[j] ? note[i] - note[j] : note[j] - note[i]) % 12u];
    }
    return n ? c + (int32_t)(hi - lo) / 6 : c;
}

/* the keys that closed together (one scan of the matrix): the phantoms among them muted, the rest passed on.
 * A phantom always comes with the press that completes its rectangle, so only new keys are looked at */
static void xk_flush(void)
{
    uint32_t i, guard, q0;
    if (!xk_nnew)
        return;
    for (guard = 0; !x10_ghost_off && guard < 8u; guard++) {
        int found = -1;
        int32_t best = 0;
        uint32_t r1, r2, c1, c2, q;
        for (r1 = 0; r1 < 7u && found < 0; r1++)
            for (r2 = r1 + 1u; r2 < 7u && found < 0; r2++)
                for (c1 = 0; c1 < 7u && found < 0; c1++)
                    for (c2 = c1 + 1u; c2 < 7u; c2++) {
                        int k[4] = {xk_at(r1, c1), xk_at(r1, c2), xk_at(r2, c1), xk_at(r2, c2)};
                        uint32_t nnew = 0, ok = 1;
                        for (q = 0; q < 4u; q++) {
                            ok &= k[q] >= 0 && xk_down[k[q]] && !xk_mute[k[q]];
                            nnew += k[q] >= 0 && xk_new[k[q]];
                        }
                        if (!ok || nnew < 2u)
                            continue;
                        for (q = 0; q < 4u; q++)
                            if (xk_new[k[q]]) {
                                int32_t c = xk_cost((uint32_t)k[q]);
                                if (found < 0 || c < best)
                                    best = c, found = k[q];
                            }
                        break;
                    }
        if (found < 0)
            break;
        xk_mute[found] = 1;
        x10_ghosts++;
    }
    for (q0 = 0; q0 < 2u; q0++)                  /* (BLUE first: a key struck with it is its function) */
        for (i = 0; i < X10_NKEYS; i++)
            if (xk_new[i] && (q0 || X10_KEYS[i].own.type == XK_BLUE)) {
                xk_new[i] = 0;
                if (xk_down[i] && !xk_mute[i])
                    xk_apply(i, 1);
            }
    xk_nnew = 0;
}

/* key i just closed: does it complete three corners of a rectangle, so that a phantom comes right after it? */
static int xk_expects(uint32_t i)
{
    uint32_t r = X10_KEYS[i].row, c = X10_KEYS[i].col, r2, c2;
    for (r2 = 0; r2 < 7u; r2++)
        for (c2 = 0; c2 < 7u; c2++) {
            int a, b, d;
            if (r2 == r || c2 == c)
                continue;
            a = xk_at(r, c2), b = xk_at(r2, c), d = xk_at(r2, c2);
            if (a < 0 || b < 0 || d < 0)
                continue;
            if ((xk_down[a] != 0) + (xk_down[b] != 0) + (xk_down[d] != 0) >= 2)
                return 1;
        }
    return 0;
}

/* a key event. batch: more events of the same scan may follow, x10_keys_end() comes after them (the event device);
 * else (the window system hands them over one by one) a key that may have a phantom waits for it, a few ms at most
 * (x10_keys_tick), and every other key is passed on at once */
static int x10_key(uint32_t code, int down, int batch)
{
    int i = xk_find(code);
    if (i < 0)
        return 0;
    pthread_mutex_lock(&x10_in_mx);
    if (down && !xk_down[i]) {
        xk_down[i] = 1;
        xk_mute[i] = 0;
        xk_new[i] = 1;
        if (!xk_nnew++)
            xk_new_ns = x10_ns();
        if (!batch && (x10_ghost_off || !xk_expects((uint32_t)i)))
            xk_flush();
    } else if (!down && xk_down[i]) {
        if (xk_nnew)
            xk_flush();
        xk_down[i] = 0;
        xk_mute[i] = 0;
        xk_apply((uint32_t)i, 0);
    }
    pthread_cond_signal(&x10_in_cv);
    pthread_mutex_unlock(&x10_in_mx);
    return 1;
}
static void x10_keys_end(void)
{
    if (!xk_nnew)
        return;
    pthread_mutex_lock(&x10_in_mx);
    if (!x10_ghost_off) {                        /* three corners and no fourth: a keyboard with diodes */
        uint32_t r1, r2, c1, c2;
        for (r1 = 0; r1 < 7u; r1++)
            for (r2 = r1 + 1u; r2 < 7u; r2++)
                for (c1 = 0; c1 < 7u; c1++)
                    for (c2 = c1 + 1u; c2 < 7u; c2++) {
                        int k[4] = {xk_at(r1, c1), xk_at(r1, c2), xk_at(r2, c1), xk_at(r2, c2)};
                        uint32_t q, n = 0, nn = 0;
                        for (q = 0; q < 4u; q++)
                            n += k[q] >= 0 && xk_down[k[q]], nn += k[q] >= 0 && xk_new[k[q]];
                        if (n == 3u && nn && k[0] >= 0 && k[1] >= 0 && k[2] >= 0 && k[3] >= 0 && ++x10_ghost_no >= 6u)
                            x10_ghost_off = 1;
                    }
    }
    xk_flush();
    pthread_cond_signal(&x10_in_cv);
    pthread_mutex_unlock(&x10_in_mx);
}
static void x10_keys_tick(void)                  /* the audio thread, each block */
{
    if (xk_nnew && x10_ns() - xk_new_ns > 5000000ull)
        x10_keys_end();
}
static void x10_keys_release(void)               /* the window lost the keyboard: nothing stays held */
{
    uint32_t i;
    pthread_mutex_lock(&x10_in_mx);
    for (i = 0; i < X10_NKEYS; i++) {
        xk_down[i] = xk_mute[i] = xk_new[i] = 0;
        xk_apply(i, 0);                          /* (BLUE too, and the layer it holds) */
    }
    xk_nnew = 0;
    pthread_mutex_unlock(&x10_in_mx);
}

/* ------------------------------------------------------------- touch --- */
/* On the FM-1's screen: KNOB 1..4 are the four columns, where the dials are drawn. On the strip beside it, from the
 * top: PRESETS (the sound), ALGORITHM (the track), SELECT, MASTER. Up or right is on, down or left is back.
 *   flick    the sound, the track, the page: one step, however far the finger goes; lift it for the next
 *   drag     KNOB 1..4, the tempo, MASTER: a click every few pixels, a little more on a fast drag
 * Neither starts before the finger has moved TOUCH_DEAD pixels, and the way it first goes is the one that counts.
 * A tap: a track's number picks it; the little keyboard at the bottom opens the map of the keys (so does BACK) */
#define STRIP_X 240
#define STRIP_ZH 48
#define TOUCH_DEAD 9
#define TOUCH_FLICK 26
static struct { int on, zone, x0, y0, last, axis, acc, fired; uint64_t t0; } x10_t;
static volatile int x10_touch_zone = -1;
static volatile int x10_sel_pages;               /* SELECT turns pages now (else the tempo): x10_panel.h */

static void x10_turn_in(int zone, int steps)     /* (x10_in_mx held) */
{
    static const uint8_t ROLE[TZ_COUNT] = {EN_PRESET, EN_ALGO, EN_SELECT, 0, 0, EN_K1, EN_K2, EN_K3, EN_K4};
    if (zone == TZ_MASTER) {
        int32_t v = x10_master + steps * 5;
        x10_master = v < 0 ? 0 : v > 1023 ? 1023 : v;
    } else {
        fm1_in.enc_steps[PANEL_DEFAULT.enc[ROLE[zone]]] = (int16_t)(fm1_in.enc_steps[PANEL_DEFAULT.enc[ROLE[zone]]] + steps);
    }
}
static void x10_turn(int zone, int steps)
{
    if (!steps)
        return;
    pthread_mutex_lock(&x10_in_mx);
    x10_turn_in(zone, steps);
    pthread_cond_signal(&x10_in_cv);
    pthread_mutex_unlock(&x10_in_mx);
}
static void x10_touch(int action, int x, int y)  /* 0 down, 1 up, 2 move, 3 cancel */
{
    int d, flick;
    if (action == 0) {
        if (x10_legend || x10_blue_map) {
            x10_legend = 0;
            x10_t.on = 0;
            return;
        }
        memset(&x10_t, 0, sizeof x10_t);
        x10_t.on = 1;
        x10_t.zone = x >= STRIP_X ? (y < 0 ? 0 : y / STRIP_ZH > TZ_KEYS ? TZ_KEYS : y / STRIP_ZH)
                                  : TZ_K1 + (x < 0 ? 0 : x / 60 > 3 ? 3 : x / 60);
        x10_t.x0 = x, x10_t.y0 = y;
        x10_t.t0 = x10_ns();
        x10_touch_zone = x10_t.zone;
        return;
    }
    if (!x10_t.on)
        return;
    flick = x10_t.zone == TZ_PRESET || x10_t.zone == TZ_TRACK || (x10_t.zone == TZ_SELECT && x10_sel_pages);
    if (action == 2 && x10_t.zone != TZ_KEYS) {
        int dx = x - x10_t.x0, dy = x10_t.y0 - y, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        if (!x10_t.axis) {
            if (ax < TOUCH_DEAD && ay < TOUCH_DEAD)
                return;
            x10_t.axis = ax > ay ? 1 : 2;
            x10_t.last = x10_t.axis == 1 ? dx : dy;
        }
        d = x10_t.axis == 1 ? dx : dy;
        if (flick) {
            if (!x10_t.fired && (d >= TOUCH_FLICK || d <= -TOUCH_FLICK)) {
                x10_t.fired = 1;
                x10_turn(x10_t.zone, d > 0 ? 1 : -1);
            }
        } else if (!x10_t.fired) {
            int m = d - x10_t.last, a = m < 0 ? -m : m, px = x10_t.zone == TZ_MASTER ? 1 : x10_t.zone == TZ_SELECT ? 12 : 10, n;
            x10_t.last = d;
            x10_t.acc += x10_t.zone == TZ_MASTER ? m : m * (a >= 24 ? 3 : a >= 12 ? 2 : 1);
            n = x10_t.acc / px;
            x10_t.acc -= n * px;
            x10_turn(x10_t.zone, n);
        }
        return;
    }
    if (action == 1 && !x10_t.axis && x10_ns() - x10_t.t0 < 400000000ull) {
        if (x10_t.zone == TZ_KEYS)
            x10_legend = 1;
        else if (x10_t.zone == TZ_TRACK)
            x10_track_req = (uint32_t)(x10_t.x0 >= STRIP_X + 60 ? 4 : x10_t.x0 >= STRIP_X + 44 ? 3 : x10_t.x0 >= STRIP_X + 28 ? 2 : 1);
        pthread_cond_signal(&x10_in_cv);
    }
    if (action != 2) {
        x10_t.on = 0;
        x10_touch_zone = -1;
    }
}
