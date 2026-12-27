/*
 * VOLUMEBOX.H
 *   Shows how loud the computer is for a moment, in every program, after
 *   one of the volume keys. The keyboard stays where it is.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "volume.h"

/* What it is on the screen by; also for the tests. */
#define VOLUMEBOX_CLASS L"PMShellVolume"

/* pv is NULL if there is no sound device. A box that is up shows the new volume. */
void VolumeBox_Show(const VOLUME *pv);

/* The same box with two words in place of the volume, for the keyboard language. */
void VolumeBox_ShowWords(const WCHAR *pszWhat, const WCHAR *pszHow);
