/*
 * DRIVES.H
 *   Drives that are plugged in and out, which Explorer would tell of: a
 *   notification when one comes or goes, and Windows' own dialog to
 *   remove one safely.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* A bit for each drive that can be unplugged and has something in it; bit 0 is A. */
DWORD Drives_GetRemovable(void);

/* "E:, F:" */
void Drives_GetNames(DWORD dwDrives, WCHAR *pszOut, UINT cchOut);

/* WM_DEVICECHANGE has come. */
void Drives_OnChange(WPARAM wParam, LPARAM lParam);
