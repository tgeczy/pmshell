/*
 * MINIMIZED.H
 *   The minimized windows along the bottom of the screen, as icons with
 *   their names, as in Windows 3.1. For the mouse: a double click opens
 *   one again. The keyboard has the list of open windows for that.
 *
 *   Windows has small bars of its own for them, but while those are to be
 *   seen it does not tell any shell of the volume keys, of new windows or
 *   of windows that blink.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* From here on they are shown. */
void Minimized_Start(void);
void Minimized_Stop(void);

/* Something may have changed: looks again in a moment, once for many of these. */
void Minimized_LookSoon(void);

/* A message to the shell about a window; nCode is HSHELL_*. */
void Minimized_OnShellHook(WPARAM nCode, HWND hwnd);
