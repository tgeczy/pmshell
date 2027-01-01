/*
 * SPIN.H
 *   A lock for a few lines of code that only copy something. It needs no
 *   preparation, so any thread can use it at any time. Shared with File
 *   Manager.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

/* Nothing that can wait, or that calls back, may stand between the two. */
#define Spin_Take(pnLock)   do { while (InterlockedExchange((pnLock), 1) != 0) Sleep(1); } while (0)
#define Spin_Give(pnLock)   ((void)InterlockedExchange((pnLock), 0))
