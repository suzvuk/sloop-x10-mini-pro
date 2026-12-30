// SPDX-License-Identifier: GPL-3.0-only
package org.sloop.x10;


/** The native side (src/x10_android.c). */
final class Engine {
    static { System.loadLibrary("sloop"); }
    static native int start(String dir);
    static native void pause(boolean on);
    static native void pixels(short[] rgb565, int firstRow, int endRow);
    static native int frame(int ms);
    static native void redraw();
    static native boolean key(int scanCode, boolean down);
    static native void release();
    static native void touch(int action, int x, int y);
    static native void battery(int pct);
    static native void recLatency(int samples);
    static native void render(short[] out, int frames);
    static native int listen();
    static native boolean helper(int ms);
    static native int direct(int frames);
    static native void directOff();
    static native boolean isDirect();
    static native String stats();
    private Engine() {}
}
