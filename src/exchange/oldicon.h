/*
 * OLDICON.H
 *   The picture of a program as Windows NT keeps it in a group: 32 by 32 in
 *   16 colors, as it lies in an icon file.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

#define OLDICON_CB  (40 + 16 * 4 + 32 * 16 + 32 * 4)

/* Picture iIcon of the file, or the one with the number -iIcon. FALSE if there is none. */
BOOL OldIcon_Make(const WCHAR *pszFile, int iIcon, BYTE *pbIcon);
