/*
 * APPWINDOWS.H
 *   Which program an open window is of, and whether that is the one a
 *   program item starts.
 *
 *   Windows has a name of its own for many programs, and always for an app
 *   of the Store. Where a window or an item has none, the program file
 *   tells. Some items start a small program that only finds the real one,
 *   which is then named in what follows it on the command line.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

typedef struct APPID {
    WCHAR szName[256];          /* Windows' own, or "" */
    WCHAR szProgram[MAX_PATH];  /* the whole path of its file, or "" */
    WCHAR szArguments[512];     /* only of an item */
} APPID;

/* pszPath: the file of an item, or an app. This reads the file and never looks for a program that is gone. */
void AppWindows_GetOfItem(const WCHAR *pszPath, APPID *pai);

/* The real one behind g_sysint. */
void AppWindows_GetOfWindow(HWND hwnd, APPID *pai);

BOOL AppWindows_IsSame(const APPID *paiItem, const APPID *paiWindow);

/*
 * The open windows of an item: those here with the one used last in front,
 * then those of other desktops. Returns how many there are.
 */
UINT AppWindows_List(const WCHAR *pszPath, HWND *phwnd, UINT cMax);
