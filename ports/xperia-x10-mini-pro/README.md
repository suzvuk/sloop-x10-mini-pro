# SLOOP on the Sony Ericsson Xperia X10 mini pro

The SLOOP firmware of the M-VAVE FM-1 as an Android app (1.6 and up) for the X10 mini pro (U20i / U20a, "mimmi"). Only the FM-1's hardware layer is replaced; SLOOP's sources are compiled as
they are, but for the timing of live recording (`patch_seq.py`). GPL-3.0,
as SLOOP and Felucca.

## Playing

Slide the keyboard out and hold the phone sideways. The letters are a piano, and nothing else:

```
  Q    W    E    R    T    Y    U    I    O    P
  -    C#4  D#4  -    F#4  G#4  A#4  -    C#5  D#5         black keys
  A    S    D    F    G    H    J    K    L    DEL
  C4   D4   E4   F4   G4   A4   B4   C5   D5   -           white keys
  Z    X    C    V    B    N    M    ,    .    ENTER
  F3   G3   A3   B3   E5   F5   G5   -    -    PLAY        the white keys below and above
  BLUE SHFT ?!   <    [  SPACE  ]    >    '    SYM         silent, but for BLUE
```

Volume rocker: OCT- (left), OCT+ (right). Camera: REC. MENU: HOME. BACK: this map (hold it to leave the app).

- **Drums, steps and the other sixteens:** two rows of eight pads, Q-I are 1-8, A-K 9-16; the row below has the black keys.
- **BLUE (bottom left) held** shows and gives the functions:

```
  Q FX    W SEL   E ENV   R LFO   T EDIT  Y GLO   U I O P   track 1 2 3 4
  A HOME  S SAVE  D ARP   F SEQ   G PLAY  H REC   J K       sound back / on
  Z OCT-  X OCT+                                  N M       page or tempo down / up
```

  FX, SEL, EDIT, GLO, SAVE, ARP and SEQ stay pressed for as long as BLUE does: tap Q, keep BLUE down, and the letters are the
  punch-in effects. Let go of BLUE at once and it was a tap: the page opens. MENU while BLUE is down locks the layer open.
- **Screen:** drag on a dial's column for KNOB 1-4. On the strip, flick SOUND, TRACK and PAGE for one step each (or tap a
  track's number); drag TEMPO and MASTER. The small keyboard shows what the keys do now; a tap opens the map.
- No sound? A deep bass (808 BOOM, track 1) needs headphones: the phone's speaker plays nothing that low. Try track 2.
- Everything else is as in SLOOP's own GUIDE.md. The project is kept when the app closes.

## Sound and keys without the detour

Android plays through a mixer with long buffers: on this phone some 180 ms from key to ear, the same for every note (`loopTrack` in
`SloopActivity.java`; an ordinary AudioTrack: 220-270 ms). Recording over the song takes that back (`patch_seq.py`). With root, the app starts a small helper
(`src/helper.c`) that opens the audio driver and the keyboard for it: two buffers of 192 frames (9 ms; the FM-1's own are 256),
and all the keys of one keyboard scan at once. No permission on the phone is changed, and the app itself does not run as
root. Without root everything works, with Android's delay.

`adb shell am start -n org.sloop.x10/.SloopActivity --ei frames 192` sets the buffer (under 192 the phone's DSP runs dry), `--ei root 0` stops the app
from asking for root, `--ei stats 1` logs the load (`adb logcat -s sloop`).

## The keyboard's limits

- 7 x 7 matrix read without diodes: some three-key chords close a fourth, phantom key. The layout avoids most of them, a
  filter (`src/x10_input.h`) mutes the rest: 97 % of all triads come out right in `host/ghost_test.c`, every major and minor one.
- While a key is held the phone's driver looks at the others every 20 ms.

## Not in this port

USB (audio, MIDI, the web editor), the MIDI jack, firmware updates.

## State

Played on a U20i with Android 1.6 (1.1.A.0.8), rooted. SLOOP's own sound tests (`tests/golden.txt`, 167 renders) come out
bit-identical on its ARM11. Not tried: headphones on the direct sound path, sessions of hours, other phones, Android 2.1 on
the phone itself (only in the emulator).

## Building

`./build.sh` makes `build/sloop-x10.apk`, `./phone.sh` puts it on the phone. `./build.sh host` builds the same port for a Mac,
driven by a script (`host/host.c`), with its tests `build/ghost_test` (the keyboard) and `build/rec_test` (recording);
`./build.sh armtest` SLOOP's sound tests for a shell on the phone; `EMU=1 ./build.sh` a build for the Android 2.1 emulator
(`./emu.sh start`).

The build is repeatable: the same sources give the same app, and `./compare_apk.py A.apk B.apk` shows it, file by file, the
signature aside. `.github/workflows/xperia-x10-mini-pro.yml` does both on GitHub. A Mac and a Linux PC give the same app too; for
that the old GCC gets a Mac's `qsort` on Linux (`gcc_sort.c`).

The tools, unpacked into `toolchain/` (or where `X10_TOOLCHAIN` points; on Linux: `-linux-x86_64` and `-linux` instead of
`-darwin-x86_64` and `-macosx`):

| Where | What |
| --- | --- |
| `ndk/android-ndk-r10e/` | dl.google.com/android/repository/android-ndk-r10e-darwin-x86_64.zip (the last with Android 1.6 and ARMv6) |
| `sdk/platforms/` | .../android-2.1_r03-linux.zip |
| `sdk/build-tools/` | .../build-tools_r28.0.3-macosx.zip |
| `sdk/` | .../tools_r25.2.5-macosx.zip (the emulator only) |
| `jdk/` | a JDK 8 (Azul Zulu) |
| `venv/` | a Python with Pillow, for SLOOP's generators (else `python3`) |

## Releasing

Raise `versionCode` and `versionName` in `app/AndroidManifest.xml` and push. Then, on GitHub: Actions, "Release", "Run
workflow". It builds the app, signs it with the release key and publishes it, with the commits since the last release as its
changes. "Only try it" does everything but publish. The text of the release page is `RELEASE.md`.

## Credits

[SLOOP](https://github.com/isod89/sloop-fm1) by isod89, based on [Felucca](https://github.com/hugelton/Felucca) by Leo
Kuroshita / Hügelton Instruments; see README-SLOOP.md and LICENSING.md at the top of the repository for all it builds on. The keyboard's matrix and
the audio driver's ways are from Sony Ericsson's published kernel source. GPL-3.0-only, as SLOOP.
