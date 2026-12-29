/*
 * STANDIN.H
 *   Stands in for a folder window of Explorer's, for a program that wants
 *   to show a file in its folder.
 *
 *   Such a program calls SHOpenFolderAndSelectItems. That looks for a
 *   window with the folder in the list Windows keeps of them, asks the
 *   window for its view, and has the view select the file. This is as much
 *   of a window as that takes.
 *
 *   Used by PMShell and by its File Manager, so it needs nothing of either.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>
#include <shlobj.h>
#include <exdisp.h>
#include <servprov.h>

typedef struct STANDIN STANDIN;

struct STANDIN {
    IWebBrowserApp   web;
    IServiceProvider prov;
    IShellView       view;
    LONG             cRefs;
    HWND             hwnd;
    void           (*pfnSelected)(STANDIN *ps, LPCITEMIDLIST pidlItem);
};

/*
 * The memory is the caller's, and is still there when nobody can call any
 * more. pfnSelected is called once for each file, with where it is in the
 * folder; it is to be quick.
 */
void StandIn_Init(STANDIN *ps, HWND hwnd, void (*pfnSelected)(STANDIN *, LPCITEMIDLIST));

/* What the list of the folder windows takes. */
IDispatch *StandIn_GetDispatch(STANDIN *ps);
