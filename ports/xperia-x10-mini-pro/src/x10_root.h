/* SPDX-License-Identifier: GPL-3.0-only */
/* The app and its helper (helper.c, started through su): one request, one answer, over an abstract UNIX socket.
 * The helper opens the two devices an app may not, and hands the open files over; the app stays an ordinary app
 * and no permission in /dev changes. When the socket closes, the helper puts the CPU governor back and ends. */
#pragma once
#include <stdint.h>
#define X10_SOCK "sloop.x10"
enum { RQ_PCM = 'A', RQ_KEYS = 'K', RQ_SND = 'S', RQ_FIFO = 'T', RQ_SPEED = 'G' };
typedef struct { int32_t op, arg; } x10_rq_t;    /* RQ_FIFO: a thread id, priority << 24; RQ_SPEED: 1 full, 0 as it was */
/* the answer: an int32 (0, or -errno); PCM / KEYS / SND: with the file as SCM_RIGHTS */
