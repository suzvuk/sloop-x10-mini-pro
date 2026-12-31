SLOOP @SLOOP@ for the Sony Ericsson Xperia X10 mini pro, version @VERSION@ of the port.

@CHANGES@
**Installing**

1. Enable "Unknown sources" in the phone's application settings.
2. Download the APK on a computer (the phone's own browser is too old for GitHub) and run `adb install -r` with it over USB, or copy it to the memory card and open it with a file manager. Installed over an earlier version, it keeps your songs.
3. On a rooted phone, allow root access on the first start. The app then switches to the low-latency audio path by itself.

**Root (highly recommended)**

The app works without root, but rooting the phone is highly recommended. It greatly improves responsiveness: the delay between a key and its sound drops from about 180 ms to about 15 to 20 ms (estimated), which is what makes live playing possible.

The phone used for this port (U20i, Android 1.6, build 1.1.A.0.8) was rooted with **Universal Androot 1.6.2 beta 5**. Rooting is done at your own risk.

**Notes**

- Requires Android 1.6 or later. Tested on a U20i with Android 1.6.
- While the app is open, the media volume is raised to at least 80 %. Turn MASTER down before using headphones; they have not been tested with the low-latency path.
- USB audio, MIDI and the web editor are not included.

The controls are described in the [port's README](@REPO@/blob/@TAG@/ports/xperia-x10-mini-pro/README.md). Built by GitHub Actions from the tag `@TAG@`. GPL-3.0.

SHA-256: `@SHA256@`
