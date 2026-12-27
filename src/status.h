/*
 * STATUS.H
 *   What Explorer shows with icons of its own beside those of the
 *   programs: the volume, the network, the battery and the clock. Here
 *   they are the last lines of the list on Windows+B. The touch keyboard is
 *   there too, on a computer with a screen that can be touched.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

enum { STATUS_TOUCH, STATUS_DRIVES, STATUS_VOLUME, STATUS_NETWORK, STATUS_BATTERY, STATUS_CLOCK, STATUS_COUNT };

/* How it stands now, in words. FALSE if this computer has none, as with a battery. */
BOOL Status_GetText(int nWhat, WCHAR *pszOut, UINT cchOut);

/* Opens what Windows has for it. With fMore the other one: the settings of the sound rather than the volume, say. */
void Status_Open(int nWhat, BOOL fMore);

/* The time of day without the seconds, as the user has Windows write it. */
void Status_GetTime(WCHAR *pszOut, UINT cchOut);
