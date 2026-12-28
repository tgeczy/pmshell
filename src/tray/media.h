/*
 * MEDIA.H
 *   Tells the program that plays something to pause, go on or skip.
 *
 *   From Windows 10 1809 on Windows knows what plays, and whom to tell.
 *   Before that the players listen for the keys themselves, also without
 *   Explorer.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

enum { MEDIA_PLAYPAUSE, MEDIA_PLAY, MEDIA_PAUSE, MEDIA_STOP, MEDIA_NEXT, MEDIA_PREVIOUS };

/* One of MEDIA_*, for what plays now or did last. It does not wait for the answer. */
void Media_Tell(int nWhat);
