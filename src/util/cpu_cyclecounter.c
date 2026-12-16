/*
cpu_cyclecounter.c - Per-thread host cycle counter
Copyright (C) 2026  Carlos Qwqqwq

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "feature_test.h"

#include "compiler.h"
#include "dlib.h"
#include "rvtimer.h"
#include "utils.h"

#include <stdint.h>

#if defined(HOST_TARGET_WIN32)
#include <windows.h>
#endif

#if defined(HOST_TARGET_POSIX)
#include <time.h>
#endif

#if defined(HOST_TARGET_LINUX) && defined(THREAD_LOCAL) && CHECK_INCLUDE(linux/perf_event.h, 1)
#include <errno.h>
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <unistd.h>
#define RVVM_LINUX_PERF_CYCLECOUNTER 1
#endif

#if defined(RVVM_LINUX_PERF_CYCLECOUNTER)
static THREAD_LOCAL int      perf_cycle_fd    = -1;
static THREAD_LOCAL bool     perf_cycle_open  = false;
static THREAD_LOCAL bool     perf_cycle_valid = false;
static THREAD_LOCAL uint64_t perf_cycle_last  = 0;

static void rvvm_cpu_cyclecounter_init(void)
{
    if (perf_cycle_open) {
        return;
    }
    perf_cycle_open = true;

#if defined(__NR_perf_event_open)
    struct perf_event_attr attr = {0};
    attr.type                   = PERF_TYPE_HARDWARE;
    attr.size                   = sizeof(attr);
    attr.config                 = PERF_COUNT_HW_CPU_CYCLES;
    long fd                     = syscall(__NR_perf_event_open, &attr, 0, -1, -1, 0);
    if (fd >= 0) {
        perf_cycle_fd = (int)fd;
    }
#endif
}
#endif

uint64_t rvvm_cpu_cyclecounter_read(uint64_t fallback_freq)
{
#if defined(RVVM_LINUX_PERF_CYCLECOUNTER)
    rvvm_cpu_cyclecounter_init();
    if (perf_cycle_fd >= 0) {
        uint64_t cycles = 0;
        ssize_t  result;
        do {
            result = read(perf_cycle_fd, &cycles, sizeof(cycles));
        } while (result < 0 && errno == EINTR);
        if (result == (ssize_t)sizeof(cycles)) {
            perf_cycle_last  = cycles;
            perf_cycle_valid = true;
            return cycles;
        }
        if (perf_cycle_valid) {
            return perf_cycle_last;
        }
        close(perf_cycle_fd);
        perf_cycle_fd = -1;
    }
#endif

#if defined(HOST_TARGET_WIN32)
    static BOOL(WINAPI * query_thread_cycle_time)(HANDLE, PULONG64);
    DO_ONCE({ query_thread_cycle_time = dlib_get_symbol("kernel32.dll", "QueryThreadCycleTime"); });
    if (query_thread_cycle_time) {
        uint64_t cycles = 0;
        if (query_thread_cycle_time(GetCurrentThread(), &cycles)) {
            return cycles;
        }
    }

    FILETIME creation_time = ZERO_INIT, exit_time = ZERO_INIT, kernel_time = ZERO_INIT, user_time = ZERO_INIT;
    if (GetThreadTimes(GetCurrentThread(), &creation_time, &exit_time, &kernel_time, &user_time)) {
        uint64_t ticks  = ((uint64_t)kernel_time.dwHighDateTime << 32) | kernel_time.dwLowDateTime;
        ticks          += ((uint64_t)user_time.dwHighDateTime << 32) | user_time.dwLowDateTime;
        return rvtimer_convert_freq(ticks, 10000000ULL, fallback_freq);
    }
#endif

#if defined(HOST_TARGET_POSIX) && defined(CLOCK_THREAD_CPUTIME_ID)
    struct timespec ts = ZERO_INIT;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0) {
        return rvtimer_convert_freq((uint64_t)ts.tv_sec, 1, fallback_freq)
             + rvtimer_convert_freq((uint64_t)ts.tv_nsec, 1000000000ULL, fallback_freq);
    }
#endif

    // shortcut: targets without a per-thread CPU clock use monotonic time until
    // the host provides a thread-specific counter.
    return rvtimer_clocksource(fallback_freq);
}

void rvvm_cpu_cyclecounter_deinit(void)
{
#if defined(RVVM_LINUX_PERF_CYCLECOUNTER)
    if (perf_cycle_fd >= 0) {
        close(perf_cycle_fd);
        perf_cycle_fd = -1;
    }
    perf_cycle_open  = false;
    perf_cycle_valid = false;
    perf_cycle_last  = 0;
#endif
}
