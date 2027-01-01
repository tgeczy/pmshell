/*
 * STOCKICON.C
 *   Windows' own pictures, in the size that is needed.
 *
 *   Windows Vista and later say which file each is in. Taken from there it
 *   is sharp in any size; asked for the picture itself, Windows has only the
 *   two sizes of the first screen.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "stockicon.h"

/* SHSTOCKICONINFO. In a program for Windows XP the headers do not have it. */
typedef struct STOCKINFO {
    DWORD cbSize;
    HICON hIcon;
    int   iSystemImage;
    int   iIcon;
    WCHAR szFile[MAX_PATH];
} STOCKINFO;

#define WHERE_IT_IS     0       /* SHGSI_ICONLOCATION */

typedef HRESULT (WINAPI *GETSTOCKPROC)(int nWhat, UINT uFlags, STOCKINFO *psi);

static HICON LoadStock(int nWhat, int cx)
{
    GETSTOCKPROC pfn = (GETSTOCKPROC)(void *)GetProcAddress(GetModuleHandleW(L"shell32.dll"), "SHGetStockIconInfo");
    STOCKINFO si;
    HICON hIcon = NULL;
    UINT cIcons;

    ZeroMemory(&si, sizeof(si));
    si.cbSize = sizeof(si);
    if (pfn == NULL || FAILED(pfn(nWhat, WHERE_IT_IS, &si)))
        return NULL;

    /* It says -1 for a file that is not there. */
    cIcons = PrivateExtractIconsW(si.szFile, si.iIcon, cx, cx, &hIcon, NULL, 1, 0);
    return cIcons == 1 ? hIcon : NULL;
}

/* Those of the message boxes are in every Windows. They are shared; what is returned is a copy. */
static HICON LoadOfMessages(int nWhat, int cx)
{
    const WCHAR *pszIcon = nWhat == STOCK_INFO ? (const WCHAR *)IDI_INFORMATION :
        nWhat == STOCK_WARNING ? (const WCHAR *)IDI_WARNING : nWhat == STOCK_ERROR ? (const WCHAR *)IDI_ERROR : NULL;

    return pszIcon != NULL ? CopyImage(LoadIconW(NULL, pszIcon), IMAGE_ICON, cx, cx, LR_COPYFROMRESOURCE) : NULL;
}

HICON StockIcon_Load(int nWhat, int cx)
{
    HICON hIcon = LoadStock(nWhat, cx);

    return hIcon != NULL ? hIcon : LoadOfMessages(nWhat, cx);
}
