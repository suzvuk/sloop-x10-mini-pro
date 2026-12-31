#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Do two builds of the app hold the same? Every file in them is compared but META-INF, the signature: only the owner of
the release key can make that. Exit 0: the same.   compare_apk.py A.apk B.apk"""
import hashlib
import sys
import zipfile


def files(path):
    z = zipfile.ZipFile(path)
    return {n: z.read(n) for n in z.namelist() if not n.startswith("META-INF/") and not n.endswith("/")}


a, b = files(sys.argv[1]), files(sys.argv[2])
bad = 0
for n in sorted(a.keys() | b.keys()):
    x, y = a.get(n), b.get(n)
    if x == y:
        what = "same      " + hashlib.sha256(x).hexdigest()[:16]
    elif x is None or y is None:
        what = "only in " + ("the second" if x is None else "the first")
    else:
        what = "DIFFERENT %d and %d bytes, %d of them" % (len(x), len(y), sum(p != q for p, q in zip(x, y)) + abs(len(x) - len(y)))
    bad += x != y
    print("%-36s %s" % (n, what))
print("%d of %d files differ" % (bad, len(a.keys() | b.keys())) if bad else "the same app (%d files; the signature aside)" % len(a))
sys.exit(bad != 0)
