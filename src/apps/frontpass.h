/*
 * FRONTPASS.H
 *   Lets what is being opened come to the front.
 *
 *   Windows gives a new program that right, and takes it back at the next
 *   key: Ctrl pressed after Enter, to silence a screen reader, was enough.
 *   The window then came up behind; that of "Open with" even closed again
 *   before anyone knew of it, or never came.
 *
 *   Used by PMShell and by its File Manager, so it needs nothing of either.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

/* Call it right before something is opened. It ends when that is in front, or after a few seconds. */
void FrontPass_Give(void);
