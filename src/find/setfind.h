/*
 * SETFIND.H
 *   The settings of Windows for the Find box: reads them on a thread of
 *   their own when they are wanted, keeps them as long as they are, and
 *   opens one. Nobody waits for the reading, which takes half a second.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "setlist.h"

/* To the frame, as a parcel: the settings have been read. */
#define WM_SETTINGSREAD     (WM_APP + 24)

/* Reads them, if they are neither there nor on their way. */
void SetFind_Begin(void);

/* TRUE while they are on their way. */
#define SETFIND_MOST_MS 8000    /* after that nobody waits for them any longer */
BOOL SetFind_IsReading(void);

/* What the thread has sent, or NULL if the message was not one of ours: then FALSE. */
BOOL SetFind_OnRead(void *pvList);

/* NULL as long as they are not there. Good until the next message. */
const SETLIST *SetFind_Get(void);

/* Gives the memory back. What is on its way then is not kept. */
void SetFind_Free(void);

/* TRUE for the path of an item that is a setting. */
BOOL SetFind_IsSetting(const WCHAR *pszPath);

/* FALSE if it did not open; Windows has said why. */
BOOL SetFind_Open(HWND hwndOwner, const WCHAR *pszPath);

/* Its picture in the system's image list. */
int  SetFind_GetIcon(const WCHAR *pszPath);

/* The real one behind g_sysint. The modern ones only if they can be opened here. */
void SetFind_Read(SETLIST *psl, BOOL fModern);
