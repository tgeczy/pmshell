/*
 * VIEWER.C
 *   Shows a help file in the viewer of Windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "viewer.h"

#include <shlwapi.h>

/* The window class of the help viewer. */
static const WCHAR c_szViewerClass[] = L"HH Parent";

BOOL Viewer_GetBook(const WCHAR *pszName, WCHAR *pszBook, UINT cchBook)
{
    DWORD cch = GetModuleFileNameW(NULL, pszBook, cchBook);

    if (cch == 0 || cch >= cchBook)
        return FALSE;

    PathRemoveFileSpecW(pszBook);
    if ((UINT)(lstrlenW(pszBook) + lstrlenW(pszName) + 2) > cchBook)
        return FALSE;
    return PathAppendW(pszBook, pszName);
}

/*
 * Windows marks a file that was downloaded, and the viewer then shows
 * the contents but leaves every page empty.
 */
static void TakeOffDownloadMark(const WCHAR *pszBook)
{
    WCHAR szMark[MAX_PATH + 32];

    if (lstrlenW(pszBook) >= MAX_PATH)
        return;
    wnsprintfW(szMark, ARRAYSIZE(szMark), L"%s:Zone.Identifier", pszBook);
    DeleteFileW(szMark);
}

/*
 * The viewer is a program of its own, hh.exe. It could be loaded into
 * PMShell instead, but PMShell may be the shell, and must stay small and
 * not fall with it.
 */
BOOL Viewer_GetCommand(const WCHAR *pszBook, const WCHAR *pszPage, WCHAR *pszCommand, UINT cchCommand)
{
    WCHAR szWindows[MAX_PATH];
    UINT cch = GetSystemWindowsDirectoryW(szWindows, ARRAYSIZE(szWindows));

    if (cch == 0 || cch >= ARRAYSIZE(szWindows) || !PathFileExistsW(pszBook))
        return FALSE;

    TakeOffDownloadMark(pszBook);
    return wnsprintfW(pszCommand, (int)cchCommand, L"\"%s\\hh.exe\" \"%s%s%s\"", szWindows, pszBook,
        pszPage != NULL ? L"::/" : L"", pszPage != NULL ? pszPage : L"") > 0;
}

HWND Viewer_FindOpen(const WCHAR *pszTitle)
{
    return FindWindowW(c_szViewerClass, pszTitle);
}
