/*
 * PHOTOICON.H
 *   A photo as the picture of a group. The square in its middle is made into
 *   an icon, which is kept beside the settings: the photo itself may then be
 *   moved or deleted.
 *
 *   The settings have "photo:" and the name of that icon, without a path.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The icon, in all its sizes, as it will be in the file; to be freed with Mem_Free. NULL if this photo cannot be read. */
BYTE *PhotoIcon_Make(const WCHAR *pszPhoto, DWORD *pcb);

/* One size of it. The caller destroys it. */
HICON PhotoIcon_Show(const BYTE *pb, DWORD cb, int cx);

/* Keeps it. pszValue gets what the settings are to have; its name comes from that of the photo. */
BOOL PhotoIcon_Save(const BYTE *pb, DWORD cb, const WCHAR *pszPhoto, WCHAR *pszValue, UINT cchValue);

/* What the settings have is such a picture. The name to show is that of the photo. */
BOOL PhotoIcon_IsOne(const WCHAR *pszValue);
void PhotoIcon_GetName(const WCHAR *pszFile, WCHAR *pszOut, UINT cchOut);

/* NULL if it is not there any more. The caller destroys it. */
HICON PhotoIcon_Load(const WCHAR *pszValue, int cx);

/* No group has it now: its file goes. The photo it was made of is never touched. */
void PhotoIcon_Forget(const WCHAR *pszValue);
