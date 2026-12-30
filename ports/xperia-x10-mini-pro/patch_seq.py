#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The one change to a SLOOP source, made on the build's copy (fw/src/seq.c), never in ../...

Live recording takes back the time from the ear to the key (REC_LAT): 512 samples on the FM-1, and at most half a step.
An unrooted phone is some 170 ms late, more than a step. Here the delay is x10_rec_lat, and what is more than half a step
of it moves the note, and the hold that ties it on, back by whole steps. The arp's and the rolls' notes come from the
sequencer's own grid: they keep the FM-1's value.   patch_seq.py IN OUT"""
import sys
s = open(sys.argv[1]).read()
def sub(a, b, n=1):
    global s
    if s.count(a) != n:
        sys.exit("patch_seq.py: %d places instead of %d for: %s" % (s.count(a), n, a.splitlines()[0]))
    s = s.replace(a, b)
a = s.index("static uint32_t rec_target(const track_t *t, uint32_t *later)")
e = s.index("\n}\n", a) + 3
s = s[:a] + '''static volatile uint32_t x10_rec_lat = REC_LAT;      /* key to ear in samples, as the phone's sound path has it */
static uint8_t x10_rec_grid;                         /* the note is the arp's or a roll's, not a hand's */
/* whole steps to go back, and what is left of the delay (-half a step .. half a step), clock units */
static uint32_t x10_rec_back(uint32_t slen, int32_t *rest)
{
    uint32_t lat = (x10_rec_grid ? REC_LAT : x10_rec_lat) * (uint32_t)song.g[G_BPM], n = slen ? (lat + slen / 2u) / slen : 0u;
    *rest = (int32_t)(lat - n * slen);
    return n;
}
static uint32_t rec_target(const track_t *t, uint32_t *later)
{
    uint32_t into, slen, abs = trk_grid(t, &into, &slen), back;
    int32_t rest, off, m;
    back = x10_rec_back(slen, &rest);
    off = (int32_t)into - rest;
    abs = abs > back ? abs - back : 0u;
    if (off > (int32_t)(slen / 2u)) {
        abs++;
        off -= (int32_t)slen;
    }
    if (off < -(int32_t)slen)
        off = -(int32_t)slen;
    m = slen ? (off * 64 + (off >= 0 ? (int32_t)(slen / 2u) : -(int32_t)(slen / 2u))) / (int32_t)slen : 0;
    rec_m = (int8_t)(m < MICRO_MIN ? MICRO_MIN : m > MICRO_MAX ? MICRO_MAX : m);
    *later = t->seq_abs == SEQ_NONE ? abs != t->seq_abs : (int32_t)(abs - t->seq_abs) > 0;
    return abs;
}
''' + s[e:]
sub("uint32_t len = trk_len(t), later, abs = rec_target(t, &later), idx = abs % len, k;",
    "uint32_t len = trk_len(t), later, abs = (x10_rec_grid = !hold, rec_target(t, &later)), idx = abs % len, k;")
sub("uint32_t later, abs = rec_target(t, &later), idx = abs % trk_len(t);",
    "uint32_t later, abs = (x10_rec_grid = roll_rec, rec_target(t, &later)), idx = abs % trk_len(t);")
sub("        abs = rec_target(t, &later);", "        x10_rec_grid = 1;\n        abs = rec_target(t, &later);")
sub("""    early = trk_grid(t, &into, &slen) == t->rh_last_abs;
    half = slen / 2u;
    lat = REC_LAT * (uint32_t)song.g[G_BPM];
    early = early && into <= half + (lat < half ? lat : half);""",
"""    {
        int32_t rest;
        early = trk_grid(t, &into, &slen);
        x10_rec_grid = 0;
        early = early - x10_rec_back(slen, &rest) == t->rh_last_abs;
        half = slen / 2u;
        lat = 0;
        early = early && (int32_t)into <= (int32_t)half + rest;
    }""")
sub("rec_hold(t, idx, len, nabs);", "x10_rec_hold(t, len, nabs, slen);", 2)
a = "/* a key of a recorded note is up: the hold ends with the last one */"
sub(a, """/* the sequencer enters step abs: the hold goes on into the step heard now */
static void x10_rec_hold(track_t *t, uint32_t len, uint32_t abs, uint32_t slen)
{
    int32_t rest;
    uint32_t back;
    x10_rec_grid = 0;
    back = x10_rec_back(slen, &rest);
    if (abs >= back)
        rec_hold(t, (abs - back) % len, len, abs - back);
}

""" + a)
open(sys.argv[2], "w").write(s)
