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
#include <shldisp.h>

typedef struct STANDIN STANDIN;

struct STANDIN {
    IWebBrowserApp   web;
    IServiceProvider prov;
    IShellView       view;
    IShellFolderViewDual dual;      /* Windows XP selects through this one */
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

/* A folder or a file as these calls hand it over, in an array of bytes; NULL if it is not that. For ILFree. */
/* Whether the ID list at pv ends within cb bytes. Without that nobody may walk it. */
BOOL StandIn_IsWhole(const void *pv, SIZE_T cb);

LPITEMIDLIST StandIn_ReadIdList(const VARIANT *pv);

/* What the list of the folder windows takes. */
IDispatch *StandIn_GetDispatch(STANDIN *ps);
