/*
 * PARCEL.H
 *   Hands memory from one thread to a window of ours, by a message.
 *
 *   Any program can send any message, so what comes in lParam is never
 *   used as an address: it is looked up here, and only what one of our own
 *   threads has handed over for just that window and message is given out,
 *   once. Shared with File Manager.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* As PostMessage. FALSE if it could not be sent: then the memory is still the caller's. */
BOOL Parcel_Post(HWND hwnd, UINT uMsg, WPARAM wParam, void *pv);

/* What came with the message, to be freed by the caller. NULL if it was not one of ours. */
void *Parcel_Take(HWND hwnd, UINT uMsg, LPARAM lParam);

#ifdef __cplusplus
}
#endif
