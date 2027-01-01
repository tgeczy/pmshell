/*
 * DPI.H
 *   The sizes of Windows for the screen the main window is on. Two screens
 *   can be scaled differently, and GetSystemMetrics has the first one's.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#ifndef WM_DPICHANGED
#define WM_DPICHANGED   0x02E0
#endif

/* That message, from Windows 8.1 on, says which one it is now. */
/* FALSE for a number that no screen has: any program can send the message that brings it. */
BOOL Dpi_IsOne(UINT nDpi);
void Dpi_Set(UINT nDpi);

/* The last of them, or 0 if Windows has said nothing. */
UINT Dpi_Get(void);

/* As GetSystemMetrics, for a size. */
int Dpi_Metric(int nIndex);

/* The same for a window that is not on the screen of the main one. nDpi is 0 as long as Windows has said nothing. */
int Dpi_ScaleTo(int n, UINT nDpi);

/* A size for the first screen, made one for this. */
int Dpi_Scale(int n);
