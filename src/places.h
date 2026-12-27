/*
 * PLACES.H
 *   What Explorer shows on the desktop although no file is there: the
 *   Recycle Bin, the user's own folder with the documents, pictures and
 *   downloads, and This PC, Network and Control Panel.
 *
 *   The first two are shown unless the user has hidden them in Windows
 *   ("Desktop icon settings"), the others only if the user has them shown.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* This PC, by whatever name the user's Windows calls it. */
#define PLACE_THISPC    L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}"

/* The name of a place or folder as Windows says it. FALSE if this Windows does not have it. */
BOOL Places_GetName(const WCHAR *pszPath, WCHAR *pszName, UINT cchName);

/*
 * The place with this number, from 0; FALSE after the last. The path is
 * one that Windows can open: a folder, or a name such as ::{...}. Reached
 * through g_sysint only.
 */
BOOL Places_Get(UINT iPlace, WCHAR *pszName, UINT cchName, WCHAR *pszPath, UINT cchPath);
