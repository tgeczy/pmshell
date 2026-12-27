/*
 * CLOCK.H
 *   The time of day at the right end of the bar, when PMShell is the
 *   shell. A screen reader is not told of it every minute; the clock it
 *   reads is the last line of the list on Windows+B.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

BOOL Clock_Create(HWND hwndFrame, HFONT hFont);

/* Puts it at the right end, xRight; returns the width it takes there. */
int  Clock_Layout(int xRight, int y, int cy);

void Clock_Show(BOOL fShow);

/* The clock was set, or Windows writes the time in another way now. */
void Clock_Update(void);

/* A timer of the frame; TRUE if it was the clock's. */
BOOL Clock_OnTimer(UINT_PTR idTimer);
