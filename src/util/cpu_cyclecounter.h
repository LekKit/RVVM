/*
cpu_cyclecounter.h - Per-thread host cycle counter
Copyright (C) 2026  Carlos Qwqqwq

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#ifndef RVVM_UTIL_CPU_CYCLECOUNTER_H
#define RVVM_UTIL_CPU_CYCLECOUNTER_H

#include <stdint.h>

// Read cycles used by the calling host thread. Use frequency-scaled thread CPU
// time when the host does not expose a usable hardware cycle counter.
uint64_t rvvm_cpu_cyclecounter_read(uint64_t fallback_freq);
void     rvvm_cpu_cyclecounter_deinit(void);

#endif
