/* SPDX-License-Identifier: GPL-3.0-only */
/* The phone around the port: JNI, and the two short cuts a rooted phone allows (x10_root.h):
 *   sound   straight into the driver (/dev/msm_pcm_out, qdsp5/audio_out.c). It plays two buffers in turn and takes
 *           whatever length each write has, up to its 9600 bytes: two of 256 frames, as the FM-1's own DMA.
 *           Android's mixer always fills them (27 or 54 ms each) and keeps two more of its own in front
 *   keys    straight from the keyboard's event device, all the keys of one matrix scan together
 * Without root: AudioTrack and key events, from the activity. */
#include <jni.h>
#include <android/log.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <stddef.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/uio.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <linux/input.h>
#include "x10_port.h"
#include "x10_root.h"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "sloop", __VA_ARGS__)

#define AUDIO_START _IOW('a', 0, unsigned)
#define AUDIO_STOP _IOW('a', 1, unsigned)
#define AUDIO_GET_CONFIG _IOR('a', 3, unsigned)
#define AUDIO_SET_CONFIG _IOW('a', 4, unsigned)
struct msm_audio_config { uint32_t buffer_size, buffer_count, channel_count, sample_rate, type, unused[3]; };

static uint64_t now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec; }

/* -------------------------------------------------------- the helper --- */
static int srv = -1, hlp = -1;                   /* listening; the helper's connection */
static pthread_mutex_t hlp_mx = PTHREAD_MUTEX_INITIALIZER;
static int helper_listen(void)
{
    struct sockaddr_un a;
    if (srv >= 0)
        return 0;
    if ((srv = socket(AF_UNIX, SOCK_STREAM, 0)) < 0)
        return -errno;
    memset(&a, 0, sizeof a);
    a.sun_family = AF_UNIX;
    strcpy(a.sun_path + 1, X10_SOCK);
    if (bind(srv, (struct sockaddr *)&a, (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(X10_SOCK))) || listen(srv, 1)) {
        int e = errno;
        close(srv);
        srv = -1;
        return -e;
    }
    return 0;
}
static int helper_accept(int ms)                 /* 1: there; only root is let in */
{
    struct pollfd p;
    struct ucred c;
    socklen_t n = sizeof c;
    int s;
    if (hlp >= 0)
        return 1;
    p.fd = srv, p.events = POLLIN;
    if (srv < 0 || poll(&p, 1, ms) <= 0 || (s = accept(srv, 0, 0)) < 0)
        return 0;
    if (getsockopt(s, SOL_SOCKET, SO_PEERCRED, &c, &n) || c.uid != 0) {
        LOGI("helper refused: uid %d", (int)c.uid);
        close(s);
        return 0;
    }
    hlp = s;
    return 1;
}
static int helper_ask(int op, int arg, int *fd)  /* 0 or -errno; *fd: the file it opened */
{
    x10_rq_t q = {op, arg};
    int32_t rc = -EPIPE;
    struct iovec io = {&rc, sizeof rc};
    struct msghdr m;
    char c[CMSG_SPACE(sizeof(int))];
    struct cmsghdr *h;
    if (fd)
        *fd = -1;
    pthread_mutex_lock(&hlp_mx);
    if (hlp < 0) {
        pthread_mutex_unlock(&hlp_mx);
        return -ENOTCONN;
    }
    memset(&m, 0, sizeof m);
    m.msg_iov = &io, m.msg_iovlen = 1, m.msg_control = c, m.msg_controllen = sizeof c;
    if (write(hlp, &q, sizeof q) != (int)sizeof q || recvmsg(hlp, &m, 0) != (int)sizeof rc) {
        close(hlp);
        hlp = -1;
        rc = -EPIPE;
    } else if (fd && (h = CMSG_FIRSTHDR(&m)) && h->cmsg_type == SCM_RIGHTS) {
        memcpy(fd, CMSG_DATA(h), sizeof(int));
    }
    pthread_mutex_unlock(&hlp_mx);
    return rc;
}

/* ------------------------------------------------------------- sound --- */
static volatile int run;                         /* the short cuts are wanted (between resume and pause) */
static pthread_t pcm_t, key_t_;
static volatile int pcm_on, keys_on;             /* .. and in use */
static int pcm_joinable, key_joinable;
static int pcm_frames = 256;
static volatile uint32_t pcm_late;               /* writes that found the driver waiting: a gap was heard */
static volatile uint32_t pcm_h[8], pcm_wmax, pcm_wr;     /* time between writes in quarter buffers (0..1.75+), the longest, us */
static volatile uint64_t pcm_t0;
static void *pcm_thread(void *arg)
{
    static int16_t buf[2 * 2048];
    struct msm_audio_config cfg;
    int fd = (int)(intptr_t)arg, n = pcm_frames, bytes = n * 4, i, rc;
    uint64_t last;
    uint32_t quick = 0xFFFFFFFFu;                /* gaps; at first: start counting */
    setpriority(PRIO_PROCESS, 0, -19);
    rc = helper_ask(RQ_FIFO, (int)syscall(__NR_gettid) | 20 << 24, 0);
    LOGI("pcm: %d frames, real-time priority %s", n, rc ? strerror(-rc) : "yes");
    memset(&cfg, 0, sizeof cfg);
    if (ioctl(fd, AUDIO_GET_CONFIG, &cfg) == 0)
        LOGI("pcm: the driver's buffers: %u x %u bytes", cfg.buffer_count, cfg.buffer_size);
    cfg.channel_count = 2;
    cfg.sample_rate = 44100;
    rc = ioctl(fd, AUDIO_SET_CONFIG, &cfg);
    memset(buf, 0, sizeof buf);
    for (i = 0; i < 2 && !rc; i++)               /* it starts with both buffers full */
        rc = write(fd, buf, (size_t)bytes) == bytes ? 0 : -1;
    if (!rc)
        rc = ioctl(fd, AUDIO_START, 0);
    if (rc) {
        LOGI("pcm: could not start: %s", strerror(errno));
        close(fd);
        pcm_on = 0;
        return 0;
    }
    x10_rec_latency((uint32_t)(n + n / 2 + 430));    /* one to two buffers, the DSP's 5 ms and the key */
    last = now_ns();
    while (run) {
        uint64_t t;
        x10_render(buf, (uint32_t)n);
        if (write(fd, buf, (size_t)bytes) != bytes) {
            LOGI("pcm: write: %s", strerror(errno));
            break;
        }
        t = now_ns();
        {
            uint32_t us = (uint32_t)((t - last) / 1000u), q = us * 4u / ((uint32_t)n * 1000u / 44u);
            pcm_h[q > 7u ? 7u : q]++;
            if (us > pcm_wmax)
                pcm_wmax = us;
            pcm_wr++;
        }
        {   /* a gap: the speaker never waits, so sound that is missing leaves the clock ahead of what was written, for
             * good. (The DSP takes its buffers on a 5 ms clock of its own: late writes alone mean nothing) */
            static uint64_t t0, wrote;
            int64_t behind;
            if (quick == 0xFFFFFFFFu)
                t0 = t, wrote = 0, quick = 0;
            wrote += (uint32_t)n;
            behind = (int64_t)(t - t0) - (int64_t)(wrote * 1000000000ull / 44100ull);
            if (behind > 12000000) {
                quick++;
                t0 = t, wrote = 0;
            } else if (behind < 0) {
                wrote = (t - t0) * 441ull / 10000000ull;     /* (two clocks: keep the earliest) */
            }
        }
        pcm_late = quick;
        last = t;
    }
    ioctl(fd, AUDIO_STOP, 0);
    close(fd);
    pcm_on = 0;
    return 0;
}
static void *key_thread(void *arg)
{
    int fd = (int)(intptr_t)arg, rc;
    setpriority(PRIO_PROCESS, 0, -19);
    rc = helper_ask(RQ_FIFO, (int)syscall(__NR_gettid) | 21 << 24, 0);
    LOGI("keys: event device, real-time priority %s", rc ? strerror(-rc) : "yes");
    while (run) {
        struct input_event e[32];
        struct pollfd p;
        int n, i;
        p.fd = fd, p.events = POLLIN;
        if (poll(&p, 1, 200) <= 0)
            continue;
        if ((n = (int)read(fd, e, sizeof e)) <= 0)
            break;
        for (i = 0; i < n / (int)sizeof e[0]; i++)
            if (e[i].type == EV_KEY && e[i].value != 2)
                x10_ev_key(e[i].code, e[i].value, 1);
        x10_ev_keys_end();                       /* (one scan of the matrix reports all its changes at once) */
    }
    close(fd);
    keys_on = 0;
    x10_ev_release();
    return 0;
}

/* --------------------------------------------------------------- JNI --- */
#define F(ret, name) JNIEXPORT ret JNICALL Java_org_sloop_x10_Engine_##name
F(jint, start)(JNIEnv *e, jclass k, jstring dir)
{
    const char *d = (*e)->GetStringUTFChars(e, dir, 0);
    int rc = x10_start(d);
    (void)k;
    (*e)->ReleaseStringUTFChars(e, dir, d);
    return rc;
}
F(void, pause)(JNIEnv *e, jclass k, jboolean on) { (void)e; (void)k; x10_pause(on); }
/* the changed rows into the window's picture (an array: Android 1.6 may not know JNI's direct buffers) */
F(void, pixels)(JNIEnv *e, jclass k, jshortArray a, jint y0, jint y1)
{
    (void)k;
    if (y0 >= 0 && y0 < y1 && y1 <= 240)
        (*e)->SetShortArrayRegion(e, a, y0 * 320, (y1 - y0) * 320, (const jshort *)x10_front + y0 * 320);
}
F(jint, frame)(JNIEnv *e, jclass k, jint ms) { (void)e; (void)k; return x10_wait_frame(ms); }
F(void, redraw)(JNIEnv *e, jclass k) { (void)e; (void)k; x10_redraw(); }
F(jboolean, key)(JNIEnv *e, jclass k, jint code, jboolean down)     /* true: one of ours (taken) */
{
    (void)e; (void)k;
    if (keys_on)
        return JNI_TRUE;                         /* (it came through the event device already) */
    return (jboolean)x10_ev_key(code, down, 0);
}
F(void, release)(JNIEnv *e, jclass k) { (void)e; (void)k; if (!keys_on) x10_ev_release(); }
F(void, touch)(JNIEnv *e, jclass k, jint a, jint x, jint y) { (void)e; (void)k; x10_ev_touch(a, x, y); }
F(void, battery)(JNIEnv *e, jclass k, jint pct) { (void)e; (void)k; x10_ev_battery(pct); }
F(void, recLatency)(JNIEnv *e, jclass k, jint n) { (void)e; (void)k; x10_rec_latency((uint32_t)n); }
F(void, render)(JNIEnv *e, jclass k, jshortArray out, jint frames)
{
    jshort *o = (*e)->GetShortArrayElements(e, out, 0);
    (void)k;
    if (o) {
        x10_render(o, (uint32_t)frames);
        (*e)->ReleaseShortArrayElements(e, out, o, 0);
    }
}
F(jint, listen)(JNIEnv *e, jclass k) { (void)e; (void)k; return helper_listen(); }
F(jboolean, helper)(JNIEnv *e, jclass k, jint ms) { (void)e; (void)k; return (jboolean)helper_accept(ms); }
/* the short cuts on, as far as they go: bit 0 the sound, bit 1 the keys; -errno: the sound's trouble (EBUSY: Android's
 * mixer still has the driver, it lets go 3 s after its last sound) */
F(jint, direct)(JNIEnv *e, jclass k, jint frames)
{
    int fd, rc;
    (void)e; (void)k;
    run = 1;
    if (!keys_on && helper_ask(RQ_KEYS, 0, &fd) == 0 && fd >= 0) {
        if (key_joinable)
            pthread_join(key_t_, 0);
        x10_ev_release();
        keys_on = 1;
        key_joinable = pthread_create(&key_t_, 0, key_thread, (void *)(intptr_t)fd) == 0;
    }
    if (pcm_on)
        return 1 | keys_on << 1;
    if ((rc = helper_ask(RQ_PCM, 0, &fd)) != 0 || fd < 0)
        return rc ? rc : -EBADF;
    if (pcm_joinable)
        pthread_join(pcm_t, 0);
    rc = helper_ask(RQ_SPEED, 1, 0);
    LOGI("cpu at full speed: %s", rc ? strerror(-rc) : "yes");
    pcm_frames = frames < 64 ? 64 : frames > 2048 ? 2048 : frames & ~31;
    pcm_on = 1;
    pcm_joinable = pthread_create(&pcm_t, 0, pcm_thread, (void *)(intptr_t)fd) == 0;
    return 1 | keys_on << 1;
}
F(void, directOff)(JNIEnv *e, jclass k)
{
    (void)e; (void)k;
    run = 0;
    if (pcm_joinable)
        pthread_join(pcm_t, 0), pcm_joinable = 0;
    if (key_joinable)
        pthread_join(key_t_, 0), key_joinable = 0;
    helper_ask(RQ_SPEED, 0, 0);
}
F(jboolean, isDirect)(JNIEnv *e, jclass k) { (void)e; (void)k; return (jboolean)pcm_on; }
F(jstring, stats)(JNIEnv *e, jclass k)
{
    char b[256];
    x10_stats_t s;
    (void)k;
    x10_get_stats(&s, 1);
    if (pcm_on) {                                /* 44100 a second or it runs dry */
        uint64_t t = now_ns();
        if (pcm_t0)
            LOGI("pcm: %u frames/s, writes apart (1/4 buffers) %u %u %u %u %u %u %u %u+, longest %u us", (uint32_t)((uint64_t)pcm_wr * (uint32_t)pcm_frames * 1000000000ull / (t - pcm_t0)),
                 pcm_h[0], pcm_h[1], pcm_h[2], pcm_h[3], pcm_h[4], pcm_h[5], pcm_h[6], pcm_h[7], pcm_wmax);
        memset((void *)pcm_h, 0, sizeof pcm_h);
        pcm_wr = pcm_wmax = 0;
        pcm_t0 = t;
    }
    if (s.map_us)
        LOGI("BLUE to its map drawn: %u us", s.map_us);
    snprintf(b, sizeof b, "lock max %u us, off cpu %u us, peak %u, cpu %u%% avg %u us max %u us per %u frames, over %u, gaps %u, ui %u, phantoms %u%s, %s",
             s.lock_max, s.off_max, s.peak, s.cpu_pct, s.renders ? s.us_sum / s.renders : 0u, s.us_max, s.renders ? s.frames / s.renders : 0u, s.over, pcm_late,
             s.ui_frames, s.ghosts, s.ghost_off ? " (filter off: diodes)" : "", pcm_on ? "direct" : "AudioTrack");
    return (*e)->NewStringUTF(e, b);
}
