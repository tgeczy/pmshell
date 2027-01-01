/*
 * PERCENTBAR.H
 *   A progress bar with the percentage written on it, in one colour where
 *   the bar is filled and in another where it is empty, so that it can be
 *   read all the time. Used by PMShell and by File Manager, so it needs
 *   neither of them.
 *
 *   It stays the progress bar of Windows, with its real position, and only
 *   looks different: a screen reader finds what it always finds there.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

#define PERCENT_UNKNOWN     (-1)    /* an empty bar, and no number on it */

/* As the dialog opens; hwndBar is a "msctls_progress32". It begins at PERCENT_UNKNOWN. */
void PercentBar_Begin(HWND hwndBar);

/* 0 to 100, or PERCENT_UNKNOWN. What it shows already is not drawn again. */
void PercentBar_Set(HWND hwndBar, int nPercent);
