<p align="center"><img src="ports/xperia-x10-mini-pro/images/playing.gif" alt="SLOOP running on an Xperia X10 mini pro (illustration with screens from the app)" width="640"></p>

# SLOOP port for Xperia X10 Mini Pro

[SLOOP](https://github.com/isod89/sloop-fm1) is a groovebox firmware for the M-VAVE FM-1, a small synthesizer with 27 keys. This
fork runs it on the Sony Ericsson Xperia X10 mini pro, an Android phone from 2010 with a slide-out QWERTY keyboard.

The firmware's own source is compiled for the phone, with a new hardware layer underneath. The sound engine, sequencer, effects
and screens are SLOOP's: three synth tracks and a drum track, twelve synthesis engines, a step sequencer and live effects.

For the FM-1 itself, use the original repository: [isod89/sloop-fm1](https://github.com/isod89/sloop-fm1).

<table>
<tr>
<td><img src="ports/xperia-x10-mini-pro/images/piano.png" alt="Keyboard layout: letters as piano keys"></td>
<td><img src="ports/xperia-x10-mini-pro/images/steps.png" alt="Step sequencer"></td>
</tr>
<tr>
<td align="center">Keyboard layout</td>
<td align="center">Step sequencer</td>
</tr>
<tr>
<td><img src="ports/xperia-x10-mini-pro/images/effects.png" alt="Punch-in effects"></td>
<td><img src="ports/xperia-x10-mini-pro/images/envelope.png" alt="Envelope page"></td>
</tr>
<tr>
<td align="center">Punch-in effects</td>
<td align="center">Envelope page</td>
</tr>
</table>

## Motivation

The two devices are a close match. The FM-1 has a 240 x 240 screen, 27 keys, 14 buttons and 7 encoders. The phone has a
320 x 240 screen and a physical keyboard, so the FM-1's screen fits at its native resolution, with an 80 pixel strip left for
touch controls. The goal was an instrument that can be played live, which made latency the main problem to solve.

## How it works

**Hardware layer.** SLOOP keeps all register access in `firmware/hal`. The port replaces those headers: the LCD commands are
decoded into a frame buffer, the flash chip becomes a file, and the audio interrupt becomes a real-time thread. The rest of the
firmware is unchanged, except for the timing of live recording, which is patched at build time.

**Audio.** Android 1.6 adds 220 to 270 ms between a key and its sound. A looping static `AudioTrack`, written just ahead of the
mixer, brings that down to about 180 ms. On a rooted phone the app writes to the Qualcomm PCM driver directly, with two buffers
of 192 samples (the FM-1 uses 256). The resulting latency is about 15 to 20 ms.

**Root access.** The app does not run as root. A small helper opens the audio driver and the keyboard device and passes the open
files to the app.

**Keyboard.** The phone's key matrix can report a fourth key when three are held. The port knows the matrix wiring and filters
out those phantom keys. In simulation, 97 % of all triads register correctly, including every major and minor chord.

**Controls.** The letters only play notes. All functions are on the blue key, which shows a map of them while it is held. The
four main knobs are dragged on the screen; sound, track and page change one step per flick.

## Results

- **Sound:** SLOOP's 167 reference renders are bit-identical on the phone.
- **Latency:** about 15 to 20 ms with root, about 180 ms without. These are estimates from buffer sizes and mixer timing.
- **CPU load:** 20 to 30 % for eight notes and drums with most engines, 42 % for the heaviest.

## Controls

```
   W  E     T  Y  U     O  P        black keys
 A  S  D  F  G  H  J  K  L          white keys, C4 to D5
 Z  X  C  V  B  N  M                white keys, F3 to B3 and E5 to G5

 Enter    play / stop
 Camera   record
 Volume   octave
 Blue     functions, while held
```

On the drum track the top two rows are 16 pads. The complete map is in the
[port's README](ports/xperia-x10-mini-pro/README.md). SLOOP itself is documented in [GUIDE.md](GUIDE.md).

## Installing

Download the APK from [Releases](https://github.com/suzvuk/sloop-x10-mini-pro/releases/latest) on a computer. The phone's own
browser is too old to open GitHub.

On the phone, enable "Unknown sources" in Settings > Applications. Then install the APK in one of two ways.

**Over USB, with [adb](https://developer.android.com/tools/releases/platform-tools):**

1. On the phone, enable "USB debugging" in Settings > Applications > Development.
2. Connect the phone and run:

   ```
   adb install -r sloop-xperia-x10-mini-pro-<version>.apk
   ```

**From the memory card:**

1. Connect the phone as a USB drive and copy the APK to the memory card.
2. Disconnect it and open the APK on the phone with a file manager. Android 1.6 does not come with one, so it has to be installed
   first.

**Updating:** install the new version over the old one in the same way. Songs and settings are kept. Leave SLOOP with the phone's
home button first, which saves the current song. Do not uninstall the old version, as that deletes the songs.

### Root (highly recommended)

The app works without root, but rooting the phone is highly recommended. It greatly improves responsiveness: the delay between a
key and its sound drops from about 180 ms to about 15 to 20 ms, which is what makes live playing possible.

The phone used for this port (U20i, Android 1.6, build 1.1.A.0.8) was rooted with **Universal Androot 1.6.2 beta 5**. On the first
start the app asks for root access; allow it, and it switches to the low-latency audio path by itself.

Rooting is done at your own risk.

## Building

On macOS:

```
cd ports/xperia-x10-mini-pro
./build.sh      # build/sloop-x10.apk
./phone.sh      # installs it over USB
```

The required tools are listed [here](ports/xperia-x10-mini-pro/README.md#building).

[![Build](https://github.com/suzvuk/sloop-x10-mini-pro/actions/workflows/xperia-x10-mini-pro.yml/badge.svg)](https://github.com/suzvuk/sloop-x10-mini-pro/actions/workflows/xperia-x10-mini-pro.yml)
GitHub Actions builds the app from this source on every change and compares it with the released APK, file by file. The signature
is left out of the comparison, as only the release has the release key.

The app needs Android 1.6 or later.

## Limitations

- Tested on one phone, a U20i with Android 1.6.
- Low latency requires [root](#root-highly-recommended).
- USB audio, MIDI and the web editor are not included.
- Headphones have not been tested with the direct audio path.

## Credits

[SLOOP](https://github.com/isod89/sloop-fm1) by isod89, based on [Felucca](https://github.com/hugelton/Felucca) by Leo
Kuroshita / Hügelton Instruments. SLOOP's original README, with its full credits, is kept as
[README-SLOOP.md](README-SLOOP.md).

Licensed under GPL-3.0, like the original.

Xperia is a trademark of Sony Group Corporation. All other names belong to their respective owners. This is an independent
project, not affiliated with or endorsed by Sony, Ericsson or M-VAVE.
