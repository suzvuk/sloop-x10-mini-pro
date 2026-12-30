// SPDX-License-Identifier: GPL-3.0-only
package org.sloop.x10;

import android.app.Activity;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Rect;
import android.graphics.PixelFormat;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioTrack;
import android.os.Bundle;
import android.os.Handler;
import android.os.Process;
import android.os.SystemClock;
import android.util.Log;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.WindowManager;
import java.io.File;
import java.io.OutputStream;
import java.nio.ShortBuffer;

/**
 * SLOOP on the Xperia X10 mini pro. The instrument is native; this hands it the window, the keys, the touch screen and,
 * without root, the sound (AudioTrack).
 *
 * Extras, kept once given (adb shell am start -n org.sloop.x10/.SloopActivity --ei frames 256):
 *   frames  the direct path's buffer, 64..2048 (two of them are played in turn; under 192 the X10's DSP runs dry)
 *   root    0: never ask for root, 1: ask (default)
 *   loop    0: a streaming AudioTrack (safe, slow), 1: the looping one (default)
 *   stats   1: the load in the log every 2 s (this start only)
 */
public final class SloopActivity extends Activity implements SurfaceHolder.Callback {
    private static final String TAG = "sloop";
    private static final int W = 320, H = 240, EBUSY = 16;
    private SurfaceHolder holder;
    private volatile boolean surface, resumed;
    private Thread video, audio, root;
    private int frames;
    private boolean askRoot, stats, loop;
    private float sx = 1, sy = 1;
    private int ox, oy;
    private final Handler handler = new Handler();
    private final Runnable quit = new Runnable() { public void run() { finish(); } };
    private final BroadcastReceiver battery = new BroadcastReceiver() {
        @Override public void onReceive(Context c, Intent i) {
            Engine.battery(i.getIntExtra("level", 100) * 100 / Math.max(1, i.getIntExtra("scale", 100)));
        }
    };

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        // ALT_FOCUSABLE_IM: no input method between the keyboard and us (it would take the letters, and time)
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON | WindowManager.LayoutParams.FLAG_ALT_FOCUSABLE_IM);
        setVolumeControlStream(AudioManager.STREAM_MUSIC);
        SurfaceView v = new SurfaceView(this);
        holder = v.getHolder();
        holder.setFormat(PixelFormat.RGB_565);
        holder.addCallback(this);
        setContentView(v);
        v.setFocusable(true);
        v.requestFocus();
        extras(getIntent());
        Engine.start(getFilesDir().getAbsolutePath());
        Log.i(TAG, "helper socket " + Engine.listen());
    }
    @Override protected void onNewIntent(Intent i) { extras(i); }
    private void extras(Intent i) {
        SharedPreferences p = getPreferences(MODE_PRIVATE);
        SharedPreferences.Editor e = p.edit();
        if (i.hasExtra("frames")) e.putInt("frames", i.getIntExtra("frames", 192));
        if (i.hasExtra("root")) e.putInt("root", i.getIntExtra("root", 1));
        if (i.hasExtra("loop")) e.putInt("loop", i.getIntExtra("loop", 1));
        e.commit();
        frames = p.getInt("frames", 192);
        askRoot = p.getInt("root", 1) != 0;
        loop = p.getInt("loop", 1) != 0;
        stats = i.getIntExtra("stats", 0) != 0;
    }

    @Override protected void onResume() {
        super.onResume();
        resumed = true;
        registerReceiver(battery, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
        volume(true);
        Engine.pause(false);
        startAudio();
        root = new Thread("sloop-root") { @Override public void run() { shortCuts(); } };
        root.start();
    }
    @Override protected void onPause() {
        super.onPause();
        handler.removeCallbacks(quit);
        resumed = false;
        unregisterReceiver(battery);
        Engine.pause(true);                      // stops the song and saves it
        join(root);
        Engine.directOff();
        stopAudio();
        volume(false);
    }
    /** The volume keys are OCT- and OCT+ here, so a low media volume could not be turned up: at least 4/5 of it while the
     *  app is open (MASTER does the rest), and what it was afterwards, unless somebody changed it meanwhile. */
    private int volWas = -1, volSet;
    private void volume(boolean open) {
        AudioManager m = (AudioManager) getSystemService(AUDIO_SERVICE);
        int now = m.getStreamVolume(AudioManager.STREAM_MUSIC), max = m.getStreamMaxVolume(AudioManager.STREAM_MUSIC);
        if (open) {
            volSet = Math.max(now, max * 4 / 5);
            volWas = now;
            if (volSet != now) m.setStreamVolume(AudioManager.STREAM_MUSIC, volSet, 0);
            Log.i(TAG, "media volume " + now + " -> " + volSet + " of " + max);
        } else if (volWas >= 0 && now == volSet && volWas != volSet) {
            m.setStreamVolume(AudioManager.STREAM_MUSIC, volWas, 0);
        }
    }
    private static void join(Thread t) {
        if (t != null) try { t.join(4000); } catch (InterruptedException e) { }
    }

    // ---- sound: AudioTrack until (and unless) the direct path is there
    private volatile boolean track;
    private synchronized void startAudio() {
        if (track || !resumed) return;
        track = true;
        audio = new Thread("sloop-audio") {
            @Override public void run() {
                Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_AUDIO);
                int min = AudioTrack.getMinBufferSize(44100, AudioFormat.CHANNEL_CONFIGURATION_STEREO, AudioFormat.ENCODING_PCM_16BIT);
                AudioTrack t = new AudioTrack(AudioManager.STREAM_MUSIC, 44100, AudioFormat.CHANNEL_CONFIGURATION_STEREO,
                        AudioFormat.ENCODING_PCM_16BIT, min, AudioTrack.MODE_STREAM);
                Log.i(TAG, "AudioTrack: buffer " + min / 4 + " frames, state " + t.getState());
                short[] s = new short[512];
                if (t.getState() == AudioTrack.STATE_INITIALIZED && !(loop && loopTrack(min / 8))) {
                    Engine.recLatency(min / 4 + min / 8 * 5 / 2 + 600);
                    t.play();
                    while (track) {
                        Engine.render(s, 256);
                        t.write(s, 0, 512);
                    }
                    t.stop();
                }
                t.release();
            }
        };
        audio.start();
    }
    /**
     * The shortest way through Android's mixer without root. The mixer takes f frames at a time (2400 on the X10 mini pro,
     * 54 ms), then waits for the driver, which holds two such buffers. A streaming AudioTrack must queue 2 f more in front of
     * it, and what is played waits for the next gulp: 220 to 270 ms from key to ear. A static track is a piece of shared
     * memory the mixer reads in a loop. It is 2 f long here, and written a few ms ahead of where the mixer will read next, at
     * an even pace: 3 f + margin (170 ms), the same for every note.
     * False: this Android does not play it so (then the streaming track does).
     */
    private boolean loopTrack(int f) {
        final int n = 2 * f, rate = 44100;
        int blk = 192;
        while (blk > 32 && n % blk != 0) blk -= 32;
        if (n % blk != 0) return false;
        AudioTrack t = new AudioTrack(AudioManager.STREAM_MUSIC, rate, AudioFormat.CHANNEL_CONFIGURATION_STEREO,
                AudioFormat.ENCODING_PCM_16BIT, n * 4, AudioTrack.MODE_STATIC);
        short[] ring = new short[2 * n], b = new short[2 * blk];
        t.write(ring, 0, ring.length);
        if (t.getState() != AudioTrack.STATE_INITIALIZED || t.setLoopPoints(0, n, -1) != AudioTrack.SUCCESS) {
            t.release();
            return false;
        }
        long w = n, r = 0, miss = 0, reads = 0;             // frames written, read (the first round is silence)
        int margin = 3 * blk, last = 0;
        StringBuilder first = new StringBuilder();
        t.play();
        long start = System.nanoTime(), beat = start;       // beat: when the mixer took its last gulp, smoothed
        Engine.recLatency(3 * f + margin + 600);
        while (track) {
            long now = System.nanoTime();
            int p = t.getPlaybackHeadPosition() % n, d = (p - last + n) % n;
            if (d > 0) {
                for (int i = 0; i < d; i++) {               // read: silence there, should we ever be late
                    int k = 2 * ((last + i) % n);
                    ring[k] = ring[k + 1] = 0;
                }
                r += d;
                last = p;
                beat += d * 1000000000L / rate;
                long e = now - beat;
                if (e < 0 || e > 25000000L) beat = now;     // (seen late at times, never early)
                else beat += e / 16;
                if (++reads <= 8) first.append(' ').append((now - start) / 1000000).append(':').append(d);
                if (reads == 8) Log.i(TAG, "mixer: gulps at ms:frames" + first);
                if (w < r) {
                    w = (r + blk - 1) / blk * blk;
                    miss++;
                    if (margin < f - 2 * blk && now - start > 5000000000L) {   // (the app still starting: that passes)
                        margin += blk;
                        Engine.recLatency(3 * f + margin + 600);
                    }
                    Log.i(TAG, "late for the mixer (" + miss + "), margin " + margin + " frames");
                }
            }
            long want = r + (now - beat) * rate / 1000000000L + margin;
            if (want > r + n - blk) want = r + n - blk;
            boolean put = false;
            while (w < want && track) {
                Engine.render(b, blk);
                System.arraycopy(b, 0, ring, (int) (w % n) * 2, b.length);
                w += blk;
                put = true;
            }
            if (put) t.write(ring, 0, ring.length);          // (all of it: a static track is written from its start)
            else SystemClock.sleep(Math.max(1, Math.min(4, (w - want) * 1000 / rate)));
            if (reads == 0 && now - start > 1500000000L) {   // it does not move
                Log.i(TAG, "static track: not read");
                t.stop();
                t.release();
                return false;
            }
        }
        Log.i(TAG, "static track: " + reads + " gulps, late " + miss + ", margin " + margin);
        t.stop();
        t.release();
        return true;
    }
    private synchronized void stopAudio() {
        track = false;
        join(audio);
        audio = null;
    }

    /** Root: the helper through su, then the driver and the keyboard directly. Stays to watch over them. */
    private void shortCuts() {
        java.lang.Process su = null;
        boolean give = false;
        long shown = 0;
        if (!Engine.helper(0) && askRoot) {
            try {
                File h = new File(getApplicationInfo().dataDir, "lib/libsloophelper.so");
                su = Runtime.getRuntime().exec("su");
                OutputStream o = su.getOutputStream();
                // (2.1 unpacks an app's libraries without the x bit)
                o.write(("chmod 755 " + h + "\n" + h + " sloop.x10 &\nexit\n").getBytes());
                o.flush();
            } catch (Exception e) {
                Log.i(TAG, "no root: " + e.getMessage());
            }
        }
        while (resumed) {
            if (!give && !Engine.isDirect() && Engine.helper(100)) {
                stopAudio();                     // the mixer keeps the driver for 3 s after its last sound
                int r = -1;
                for (int i = 0; i < 50 && resumed && (r = Engine.direct(frames)) == -EBUSY; i++) SystemClock.sleep(100);
                Log.i(TAG, "direct " + r);
                SystemClock.sleep(300);
                if (resumed && !Engine.isDirect()) {
                    startAudio();                // no such driver here: the sound stays Android's way
                    give = true;
                }
            }
            SystemClock.sleep(100);
            if (stats && SystemClock.uptimeMillis() - shown > 2000) {
                shown = SystemClock.uptimeMillis();
                Log.i(TAG, Engine.stats());
            }
        }
    }

    // ---- screen
    public void surfaceCreated(SurfaceHolder h) {}
    public void surfaceChanged(SurfaceHolder h, int f, int w, int hh) {
        surfaceDestroyed(h);
        int z = Math.max(1, Math.min(w / W, hh / H));       // whole pixels: 1 on the phone
        sx = sy = z;
        ox = (w - W * z) / 2;
        oy = (hh - H * z) / 2;
        surface = true;
        Engine.redraw();
        final int zoom = z;
        video = new Thread("sloop-video") { @Override public void run() { show(zoom); } };
        video.start();
    }
    public void surfaceDestroyed(SurfaceHolder h) {
        surface = false;
        join(video);
        video = null;
    }
    private void show(int z) {
        Bitmap bmp = Bitmap.createBitmap(W, H, Bitmap.Config.RGB_565);
        short[] px = new short[W * H];
        ShortBuffer pb = ShortBuffer.wrap(px);
        Rect src = new Rect(), dst = new Rect(), dirty = new Rect();
        while (surface) {
            int r = Engine.frame(200);
            if (r < 0) continue;
            long t = SystemClock.uptimeMillis();
            Engine.pixels(px, r >> 16, r & 0xFFFF);
            pb.rewind();
            bmp.copyPixelsFromBuffer(pb);
            src.set(0, r >> 16, W, r & 0xFFFF);
            dst.set(ox, oy + src.top * z, ox + W * z, oy + src.bottom * z);
            dirty.set(dst);
            Canvas c = holder.lockCanvas(dirty);
            if (c == null) continue;
            if (dirty.contains(dst)) c.drawBitmap(bmp, src, dst, null);
            else { src.set(0, 0, W, H); dst.set(ox, oy, ox + W * z, oy + H * z); c.drawBitmap(bmp, src, dst, null); }
            holder.unlockCanvasAndPost(c);
            t = SystemClock.uptimeMillis() - t;
            if (stats && (r >> 16) == 0 && (r & 0xFFFF) == H) Log.i(TAG, "whole picture shown in " + t + " ms");
            if (t < 30) SystemClock.sleep(30 - t);          // 33 pictures a second are plenty
        }
    }

    // ---- hands
    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
        if (e.getKeyCode() == KeyEvent.KEYCODE_BACK) {      // tapped: the map of the keys; held: leave
            if (down && e.getRepeatCount() == 0) handler.postDelayed(quit, 900);
            else if (!down) handler.removeCallbacks(quit);
        }
        if (e.getRepeatCount() > 0) return true;
        if (stats && down) Log.i(TAG, "key " + e.getScanCode() + " reached the app after " + (SystemClock.uptimeMillis() - e.getEventTime()) + " ms");
        return Engine.key(e.getScanCode(), down) || super.dispatchKeyEvent(e);
    }
    @Override public boolean dispatchTouchEvent(MotionEvent e) {
        int a = e.getAction() & 0xFF;
        if (a <= 3) Engine.touch(a, (int) ((e.getX() - ox) / sx), (int) ((e.getY() - oy) / sy));
        return true;
    }
    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (!focus) Engine.release();
    }
}
