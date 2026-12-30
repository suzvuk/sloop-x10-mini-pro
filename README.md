<p align="center"><img src="ports/xperia-x10-mini-pro/images/playing.gif" alt="SLOOP being played on an Xperia X10 mini pro" width="640"></p>
<p align="center"><sub>The phone is a drawing. The screens are the real thing.</sub></p>

# A groovebox on a phone from 2010

The M-VAVE FM-1 is a pocket synth with 27 little keys. The Sony Ericsson Xperia X10 mini pro is a tiny Android phone with a
keyboard that slides out. This is the synth's firmware, running on the phone.

It's not a remake. It's the actual [SLOOP](https://github.com/isod89/sloop-fm1) firmware by isod89: three synth tracks and a
drum machine, twelve synth engines, a step sequencer, live effects. You just play it with your thumbs on a QWERTY keyboard.

**This is a fork.** If you own an FM-1, you want [the original](https://github.com/isod89/sloop-fm1).

<table>
<tr>
<td><img src="ports/xperia-x10-mini-pro/images/piano.png" alt="The letters as piano keys"></td>
<td><img src="ports/xperia-x10-mini-pro/images/steps.png" alt="The step sequencer"></td>
</tr>
<tr>
<td align="center">The letters are a piano</td>
<td align="center">Four kicks, four key presses</td>
</tr>
<tr>
<td><img src="ports/xperia-x10-mini-pro/images/effects.png" alt="Live effects"></td>
<td><img src="ports/xperia-x10-mini-pro/images/envelope.png" alt="An envelope page"></td>
</tr>
<tr>
<td align="center">Hold a key, wreck the mix</td>
<td align="center">And all the knobs, if you like knobs</td>
</tr>
</table>

## Why?

Because it nearly fits by accident.

The FM-1's screen is 240 x 240. The phone's is 320 x 240. So the synth's screen goes on pixel for pixel, and the strip left
over is just wide enough for the knobs it's missing.

The FM-1 has 27 keys and 14 buttons. The phone has a real keyboard, with real clicks.

And the phone's 600 MHz chip, which was slow even in 2010, turns out to be plenty. Eight notes and a drum beat take about a
quarter of it.

## It took a few tries

**It was late.** Press a key, wait a quarter of a second, hear a note. That's Android 1.6 for you, and nobody can play like
that. Some tricks got it down to 180 ms, which still felt like playing over a bad phone line. What fixed it was going around
Android completely and feeding the sound chip directly. Now it's roughly 15 to 20 ms, with smaller buffers than the FM-1 itself
uses. The catch: the phone has to be rooted.

**The keyboard makes things up.** It was built for texting, not for chords. Hold the wrong three keys and it reports a fourth
one you never touched. Going by the wiring, a plain C major could have pressed Menu for you. So there's a filter that works
out which key is the liar. Every major and minor chord on the keyboard gets through.

**The first layout was terrible.** The function buttons sat in between the notes, so every other melody opened a menu. Now the
letters play notes and do nothing else. Everything else waits behind the blue key: hold it, and the screen shows you what's
where.

**Two notes were just missing.** This phone calls its arrow keys "up" and "down". The code expected "left" and "right". B3 and
D4 didn't make a sound for a whole evening.

**But does it sound right?** SLOOP comes with 167 test sounds and a checksum for each. All 167 match on the phone, down to the
last bit.

## Playing it

```
   W  E     T  Y  U     O  P        black keys
 A  S  D  F  G  H  J  K  L          white keys, C to D
 Z  X  C  V  B  N  M                more white keys, below and above

 Enter   play / stop      Camera   record      Volume   octave
 Blue    everything else
```

On the drum track the top two rows turn into 16 pads. The full map is in
[the port's own README](ports/xperia-x10-mini-pro/README.md), and how to actually make music with it is in SLOOP's excellent
[GUIDE.md](GUIDE.md).

## Got one of these phones?

There's no ready-made app to download yet, so you'll have to build it (on a Mac, with a pile of tools from 2015):

```
cd ports/xperia-x10-mini-pro
./build.sh
./phone.sh
```

[What you need is listed here](ports/xperia-x10-mini-pro/README.md#building). It runs on Android 1.6 and up. Without root it
works too, just with the lag.

It has been played on exactly one phone. MIDI, USB audio and the web editor didn't make the trip. Headphones on the fast sound
path are untested, so turn the volume down first.

## Thanks

To isod89 for [SLOOP](https://github.com/isod89/sloop-fm1), and to Leo Kuroshita / Hügelton Instruments for
[Felucca](https://github.com/hugelton/Felucca), which SLOOP grew out of. All the music in here is their work. SLOOP's own README
is still around, in full, as [README-SLOOP.md](README-SLOOP.md), with everyone else who deserves credit.

GPL-3.0, like the original.
