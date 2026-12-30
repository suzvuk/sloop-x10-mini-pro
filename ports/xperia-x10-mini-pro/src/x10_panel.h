/* SPDX-License-Identifier: GPL-3.0-only */
/* What the phone draws beside the FM-1's screen: the touch strip (four knobs, the lights of the keys and buttons)
 * and the map of the keyboard. Main loop only, with the firmware's own canvas and font (gfx.c). */
enum { MAP_NONE, MAP_PIANO, MAP_PADS, MAP_BLUE };
static uint16_t x10_map[X10_W * X10_H];          /* a map of the keys, drawn when it opens */
static uint8_t x10_map_on;                       /* the one that covers the screen: MAP_* */

static void strip_put(uint16_t *dst, uint32_t x, uint32_t y)     /* the canvas into a frame buffer */
{
    uint32_t i, j;
    for (j = 0; j < cv_h && y + j < X10_H; j++)
        for (i = 0; i < cv_w && x + i < X10_W; i++)
            dst[(y + j) * X10_W + x + i] = swap16(cv_px[j * cv_w + i]);
    if (dst == x10_fb)
        x10_dirty((int)y, (int)(y + cv_h));
}
static int led_state(uint32_t id)                /* key id 0..40: 3 lit, 2 glowing, 1 backlit, 0 dark */
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] == (int8_t)id) {
                uint32_t b = 1u << r;
                return (fm1_led[p] & b) ? 3 : (fm1_led_dim[p] & b) ? 2 : (fm1_led_bg[p] & b) ? 1 : 0;
            }
    return 0;
}
static int note_black(uint32_t n) { return (0x54Au >> ((53u + n) % 12u)) & 1u; }
/* a key's colour on the small keyboard: st 3 lit or pressed, 2 glowing */
static uint16_t key_colour(x10_role_t r, int st)
{
    switch (r.type) {
    case XK_NOTE:
        if (note_black(r.val))
            return st == 3 ? TE_COL[song.sel & 3u] : st == 2 ? TE_DIM[song.sel & 3u] : RGB(52, 52, 60);
        return st == 3 ? TE_COL[song.sel & 3u] : st == 2 ? TE_MID[song.sel & 3u] : RGB(140, 140, 148);
    case XK_BLUE: return st == 3 ? 0xFFFFu : RGB(40, 124, 255);
    case XK_NONE: return RGB(16, 16, 18);
    default: return st == 3 ? 0xFFFFu : r.type == XK_BTN && r.val == B_PLAY ? RGB(20, 110, 60) : RGB(24, 52, 120);
    }
}
static void strip_knob(uint32_t z, const char *name, const char *val, uint16_t c, uint16_t vc, int32_t bar)
{
    int hot = x10_touch_zone == (int)z;
    cv_begin(X10_W - STRIP_X, STRIP_ZH, C_BLACK);
    cv_rect(0, 0, 1, STRIP_ZH, C_LINE);
    cv_rect(1, STRIP_ZH - 1, 79, 1, C_LINE);
    cv_rect(4, 5, 3, 36, hot ? C_WHITE : c);
    cv_text(12, 4, &FONT_S, name, hot ? C_WHITE : C_GRAY);
    if (bar >= 0) {
        cv_rect(12, 28, 62, 8, C_LINE);
        cv_rect(12, 28, bar * 62 / 1023, 8, vc);
    } else {
        cv_text(12, 23, &FONT_S, val, vc);
    }
    strip_put(x10_fb, STRIP_X, z * STRIP_ZH);
}
static void x10_strip_draw(void)
{
    static uint32_t sig[5], first = 1;
    uint32_t i, s, hot = (uint32_t)x10_touch_zone;
    char b[12];
    if (ui.force)                                /* (a page redrawn: its theme may have changed) */
        first = 1;
    {   /* PRESETS: the sound's place in the list, or the drum kit */
        uint32_t total = 0, at = is_drum(TSEL) ? (uint32_t)TDRUM->p[P_E0] : preset_pos(&total);
        s = at * 64u + song.sel * 8u + (hot == TZ_PRESET) + 1u;
        if (first || s != sig[0]) {
            sig[0] = s;
            fmt_int(b, (int32_t)at + 1);
            strip_knob(TZ_PRESET, is_drum(TSEL) ? "KIT" : "SOUND", b, TE_COL[song.sel & 3u], C_HI, -1);
        }
    }
    s = song.sel * 8u + (hot == TZ_TRACK) + 1u;
    if (first || s != sig[1]) {
        sig[1] = s;
        strip_knob(TZ_TRACK, "TRACK", "", TE_COL[song.sel & 3u], C_HI, -1);
        cv_begin(66, 18, C_BLACK);
        for (i = 0; i < 4u; i++) {
            char d[2] = {(char)('1' + i), 0};
            int on = i == song.sel;
            cv_rect((int32_t)i * 16, 0, 14, 17, on ? TE_COL[i] : C_BLACK);
            cv_text((int32_t)i * 16 + 3, 1, &FONT_S, d, on ? 0 : TE_COL[i]);
        }
        strip_put(x10_fb, STRIP_X + 12, TZ_TRACK * STRIP_ZH + 23);
    }
    {   /* SELECT: the page of the family where it turns pages, else the tempo (ui.c page_walk) */
        uint32_t n = 0, at = 0, view = !ui.home && cur_page()->scope == SC_DRUM;
        if (!ui.home && ui.layer == LY_PLAY && !rec_wait && !ft_on && !view && cur_page()->scope != SC_SONG)
            for (i = 0; i < NPAGES; i++) {
                if (PAGES[i].fam != cur_page()->fam || PAGES[i].scope == SC_SONG || PAGES[i].scope == SC_DRUM || !page_shown(&PAGES[i]))
                    continue;
                n++;
                if (i == ui.page)
                    at = n;
            }
        if (n < 2u || !at)
            n = 0;
        x10_sel_pages = n != 0u || view;
        s = (uint32_t)song.g[G_BPM] * 4096u + n * 256u + at * 16u + view * 4u + (hot == TZ_SELECT) + 1u;
        if (first || s != sig[2]) {
            sig[2] = s;
            fmt_int(b, n ? (int32_t)at : song.g[G_BPM]);
            if (n) {
                str_cpy(b + str_len(b), " / ", 4);
                fmt_int(b + str_len(b), (int32_t)n);
            }
            strip_knob(TZ_SELECT, view ? "SELECT" : n ? "PAGE" : "TEMPO", view ? "VIEW" : b, C_GRAY, C_HI, -1);
        }
    }
    s = (uint32_t)x10_master * 8u + (hot == TZ_MASTER) + 1u;
    if (first || s != sig[3]) {
        sig[3] = s;
        strip_knob(TZ_MASTER, "MASTER", "", C_GRAY, C_HI, x10_master);
    }
    {   /* the keyboard as it plays now (piano, pads, BLUE's functions), with the FM-1's lights */
        static uint32_t prev[X10_NKEYS];
        int ch = first != 0, pads = x10_pads(), fn = x10_blue && !x10_blue_ly;
        x10_role_t role[X10_NKEYS];
        uint8_t st[X10_NKEYS];
        for (i = 0; i < X10_NKEYS; i++) {
            uint32_t v;
            role[i] = xk_on[i] ? xk_as[i] : xk_role(i, fn, pads);
            st[i] = (uint8_t)(xk_on[i] ? 3 : role[i].type == XK_NOTE ? led_state(14u + role[i].val)
                            : role[i].type == XK_BTN || role[i].type == XK_LAYER ? led_state(PANEL_DEFAULT.btn[role[i].val]) : 0);
            v = role[i].type | (uint32_t)role[i].val << 4 | (uint32_t)st[i] << 12 | (uint32_t)song.sel << 16 | 1u << 20;
            ch |= v != prev[i];
            prev[i] = v;
        }
        if (ch) {
            cv_begin(X10_W - STRIP_X, X10_H - 4u * STRIP_ZH, C_BLACK);
            cv_rect(0, 0, 1, 48, C_LINE);
            for (i = 0; i < X10_NKEYS; i++) {
                const x10_key_t *k = &X10_KEYS[i];
                if (k->gx > 9u || k->code == 15)
                    continue;
                cv_rect(3 + k->gx * 77 / 10, 3 + k->gy * 11, k->code == 57 ? 21 : 6, 9, key_colour(role[i], st[i]));
            }
            strip_put(x10_fb, STRIP_X, 4u * STRIP_ZH);
        }
    }
    first = 0;
}

/* four letters fit a key with a pixel less between them */
static void map_label(int32_t x, int32_t w, int32_t y, const char *t, uint16_t c)
{
    uint32_t n = str_len(t);
    char d[2] = {0, 0};
    int32_t adv = n > 3u ? 7 : 8, q = x + (w - (int32_t)n * adv) / 2 + (n > 3u);
    for (; *t; t++, q += adv)
        d[0] = *t, cv_text(q, y, &FONT_S, d, c);
}
/* a map of the keys, over everything: as a piano, as pads, or what BLUE makes of them */
static uint32_t x10_map_sig(uint32_t kind)       /* (what it shows can change while it is open) */
{
    return kind == MAP_BLUE ? (uint32_t)(x10_sel_pages != 0) : song.sel;
}
static void x10_map_draw(uint32_t kind)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char *const H1[4] = {"", "PIANO", "16 PADS", "FUNCTIONS"};
    static const char *const DR[DRUM_LANES] = {"KIK", "KK2", "SNR", "CLP", "HAT", "OPN", "PDL", "RIM",
                                               "SN2", "LTM", "HTM", "CRS", "RID", "SHK", "CON", "COW"};
    const uint16_t blue = RGB(40, 124, 255), layer = RGB(24, 60, 150), other = RGB(38, 44, 62), off = RGB(14, 14, 16);
    int drum = kind == MAP_PADS && song.sel == TRK_DRUM;
    uint32_t i, row;
    cv_begin(X10_W, 40, C_BLACK);
    cv_text(4, 2, &FONT_S, drum ? "DRUM PADS" : H1[kind], C_WHITE);
    if (kind == MAP_BLUE) {
        cv_text(X10_W - 4 - text_w(&FONT_S, "TAP: ITS PAGE"), 2, &FONT_S, "TAP: ITS PAGE", C_HI);
        cv_rect(4, 23, 10, 10, layer);
        cv_text(20, 20, &FONT_S, "KEEP BLUE DOWN: PLAY IT ON KEYS", C_HI);
    } else {
        cv_text(X10_W - 4 - text_w(&FONT_S, "VOLUME: OCT- OCT+"), 2, &FONT_S, "VOLUME: OCT- OCT+", C_GRAY);
        cv_rect(4, 23, 10, 10, blue);
        cv_text(20, 20, &FONT_S, "FUNCTIONS", C_HI);
        cv_text(X10_W - 4 - text_w(&FONT_S, "CAMERA: REC"), 20, &FONT_S, "CAMERA: REC", RGB(255, 80, 60));
    }
    strip_put(x10_map, 0, 0);
    for (row = 0; row < 4u; row++) {
        cv_begin(X10_W, 50, C_BLACK);
        for (i = 0; i < X10_NKEYS; i++) {
            const x10_key_t *k = &X10_KEYS[i];
            int32_t x = k->gx * 32, w = k->code == 57 ? 94 : 30;
            x10_role_t r = xk_role(i, kind == MAP_BLUE, kind == MAP_PADS);
            uint16_t bg = off, fg = 0xFFFFu, cc = RGB(130, 140, 160);
            char b[8] = "";
            if (k->gx > 9u || k->gy != row || k->code == 15)
                continue;
            switch (r.type) {
            case XK_NOTE:
                bg = note_black(r.val) ? RGB(48, 48, 56) : RGB(214, 214, 220);
                fg = note_black(r.val) ? 0xFFFFu : 0u;
                cc = note_black(r.val) ? cc : RGB(120, 120, 128);
                if (kind == MAP_PIANO) {
                    uint32_t m = 53u + r.val;
                    str_cpy(b, NN[m % 12u], sizeof b);
                    fmt_int(b + str_len(b), (int32_t)(m / 12u) - 1);
                } else if (!note_black(r.val)) {
                    uint32_t q, n = 0;           /* its number among the white keys */
                    for (q = 0; q < r.val; q++)
                        n += !note_black(q);
                    if (drum)
                        str_cpy(b, DR[n % DRUM_LANES], 5);
                    else
                        fmt_int(b, (int32_t)n + 1);
                }
                break;
            case XK_BTN: case XK_LAYER:
                bg = r.type == XK_LAYER ? layer : r.val == B_PLAY ? RGB(20, 110, 60) : r.val == B_REC ? RGB(170, 30, 24) : other;
                str_cpy(b, B_NAME[r.val], sizeof b);
                break;
            case XK_TRACK:
                bg = TE_COL[r.val & 3u], fg = 0, cc = 0;
                str_cpy(b, "TR1", sizeof b);
                b[2] = (char)('1' + r.val);
                break;
            case XK_KNOB:
                bg = other;
                str_cpy(b, (r.val >> 1) == TZ_PRESET ? "SND" : x10_sel_pages ? "PAG" : "BPM", sizeof b);
                b[3] = (r.val & 1u) ? '+' : '-', b[4] = 0;
                break;
            case XK_BLUE:
                bg = blue;
                break;
            default:
                cc = RGB(64, 64, 70);
                break;
            }
            cv_rect(x + 1, 1, w, 47, bg);
            cv_text(x + 4, 4, &FONT_S, k->cap, cc);
            map_label(x + 1, w, 26, b, fg);
        }
        strip_put(x10_map, 0, 40u + row * 50u);
    }
}
