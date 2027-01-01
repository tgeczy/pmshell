/*
 * STATUSPIC.H
 *   The pictures beside the last lines on Windows+B: a speaker, a network,
 *   a battery as full as the real one, and a clock that shows the time.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* STATUS_* of status.h. It is ours, and another one as soon as it would look different. NULL if there is none. */
HICON StatusPic_Get(int nWhat);
