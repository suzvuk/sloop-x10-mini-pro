/* SPDX-License-Identifier: GPL-3.0-only */
/* sloop helper: see x10_root.h. Usage (as root): libsloophelper.so [socket name] */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stddef.h>
#include <signal.h>
#include <sched.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/uio.h>
#include <sys/ioctl.h>
#include <linux/input.h>
#include "x10_root.h"
#define GOV "/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor"
static char gov_was[32];

static int text(const char *path, char *b, int n, const char *put)
{
    int fd = open(path, put ? O_WRONLY : O_RDONLY), r;
    if (fd < 0)
        return -errno;
    if (put) {
        r = (int)write(fd, put, strlen(put));
    } else if ((r = (int)read(fd, b, (size_t)n - 1u)) >= 0) {
        b[r] = 0;
        b[strcspn(b, "\n")] = 0;
    }
    if (r < 0)
        r = -errno;
    close(fd);
    return r < 0 ? r : 0;
}
static int speed(int on)
{
    if (on) {
        if (!gov_was[0] && text(GOV, gov_was, sizeof gov_was, 0))
            return -ENOENT;
        return text(GOV, 0, 0, "performance");
    }
    if (!gov_was[0])
        return 0;
    on = text(GOV, 0, 0, gov_was);
    gov_was[0] = 0;
    return on;
}
static int keys(void)                            /* the device that has the letters */
{
    int i, fd;
    char p[32];
    for (i = 0; i < 16; i++) {
        unsigned char k[KEY_MAX / 8 + 1];
        snprintf(p, sizeof p, "/dev/input/event%d", i);
        if ((fd = open(p, O_RDONLY)) < 0)
            continue;
        memset(k, 0, sizeof k);
        if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof k), k) >= 0 && (k[KEY_Q / 8] >> (KEY_Q % 8) & 1) && (k[KEY_SPACE / 8] >> (KEY_SPACE % 8) & 1))
            return fd;
        close(fd);
    }
    return -ENODEV;
}
static int answer(int s, int32_t rc, int fd)
{
    struct iovec io = {&rc, sizeof rc};
    struct msghdr m;
    char c[CMSG_SPACE(sizeof(int))];
    memset(&m, 0, sizeof m);
    memset(c, 0, sizeof c);
    m.msg_iov = &io;
    m.msg_iovlen = 1;
    if (fd >= 0) {
        struct cmsghdr *h;
        m.msg_control = c;
        m.msg_controllen = sizeof c;
        h = CMSG_FIRSTHDR(&m);
        h->cmsg_level = SOL_SOCKET;
        h->cmsg_type = SCM_RIGHTS;
        h->cmsg_len = CMSG_LEN(sizeof(int));
        memcpy(CMSG_DATA(h), &fd, sizeof fd);
    }
    return sendmsg(s, &m, 0) == (int)sizeof rc ? 0 : -1;
}
int main(int argc, char **argv)
{
    const char *name = argc > 1 ? argv[1] : X10_SOCK;
    struct sockaddr_un a;
    x10_rq_t q;
    int s = socket(AF_UNIX, SOCK_STREAM, 0), tries;
    signal(SIGPIPE, SIG_IGN);
    signal(SIGHUP, SIG_IGN);
    memset(&a, 0, sizeof a);
    a.sun_family = AF_UNIX;
    strncpy(a.sun_path + 1, name, sizeof a.sun_path - 2);
    for (tries = 0; connect(s, (struct sockaddr *)&a, (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(name))); tries++) {
        if (tries == 20) {
            fprintf(stderr, "sloop helper: no app\n");
            return 1;
        }
        usleep(100000);
    }
    while (read(s, &q, sizeof q) == (int)sizeof q) {
        int fd = -1, rc = 0;
        switch (q.op) {
        case RQ_PCM: fd = open("/dev/msm_pcm_out", O_RDWR); rc = fd < 0 ? -errno : 0; break;
        case RQ_SND: fd = open("/dev/msm_snd", O_RDWR); rc = fd < 0 ? -errno : 0; break;
        case RQ_KEYS: fd = keys(); rc = fd < 0 ? fd : 0; break;
        case RQ_FIFO: {
            struct sched_param p;
            p.sched_priority = (q.arg >> 24) & 0x7F;
            rc = sched_setscheduler(q.arg & 0xFFFFFF, SCHED_FIFO, &p) ? -errno : 0;
            break;
        }
        case RQ_SPEED: rc = speed(q.arg); break;
        default: rc = -EINVAL;
        }
        if (answer(s, rc, rc ? -1 : fd))
            break;
        if (fd >= 0)
            close(fd);                           /* (the app has its own copy now) */
    }
    speed(0);
    return 0;
}
