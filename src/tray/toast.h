/*
 * TOAST.H
 *   Toasts: the newer kind of notification. A program hands it to Windows,
 *   not to the notification area. Windows keeps it, and Explorer shows it.
 *   Without Explorer they are read here and shown as balloons, see notify.h.
 *
 *   What can be done depends on the Windows, and is found out by asking,
 *   not from a version number: XP to 7 have no toasts, 8 and 8.1 show them
 *   to nobody but Explorer, and from Windows 10 1607 on a program may read
 *   them, if the user lets it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Sent to the frame for each new toast; lParam is a NOTE, for the frame to free. */
#define WM_TOAST    (WM_APP + 3)

/*
 * Begins or ends the reading, on a thread of its own. Toasts that were
 * there already are not sent. Where they cannot be read nothing comes.
 */
BOOL Toast_Watch(BOOL fWatch);
