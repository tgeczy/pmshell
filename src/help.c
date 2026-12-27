/*
 * HELP.C
 *   The help file and the list of keys.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "help.h"
#include "sysint.h"
#include "util.h"

/* The window class of the help viewer. */
static const WCHAR c_szViewerClass[] = L"HH Parent";

static WCHAR s_szFile[MAX_PATH];

void Help_SetFile(const WCHAR *pszFile)
{
    Str_Copy(s_szFile, ARRAYSIZE(s_szFile), pszFile);
}

void Help_ShowKeys(HWND hwndOwner)
{
    g_sysint.ShowMessage(hwndOwner, Str_Load(IDS_KEYS), Str_Load(IDS_KEYSTITLE), MB_OK);
}

/* The help file lies beside the program. */
static BOOL FindHelpFile(void)
{
    WCHAR szFolder[MAX_PATH];
    DWORD cch;

    if (s_szFile[0] == L'\0')
    {
        cch = GetModuleFileNameW(NULL, szFolder, ARRAYSIZE(szFolder));
        if (cch == 0 || cch >= ARRAYSIZE(szFolder))
            return FALSE;

        PathRemoveFileSpecW(szFolder);
        Path_Join(s_szFile, ARRAYSIZE(s_szFile), szFolder, L"pmshell.chm");
    }

    return PathFileExistsW(s_szFile);
}

/*
 * Windows marks a file that was downloaded, and the viewer then shows
 * the contents but leaves every page empty.
 */
static void TakeOffDownloadMark(void)
{
    WCHAR szMark[MAX_PATH + 32];

    Str_Copy(szMark, ARRAYSIZE(szMark), s_szFile);
    Str_Cat(szMark, ARRAYSIZE(szMark), L":Zone.Identifier");
    DeleteFileW(szMark);
}

/*
 * The viewer is a program of its own, hh.exe. It could be loaded into
 * PMShell instead, but PMShell may be the shell, and must stay small and
 * not fall with it.
 */
static BOOL StartViewer(void)
{
    WCHAR szCommand[2 * MAX_PATH + 16];
    WCHAR szWindows[MAX_PATH];
    UINT cch = GetSystemWindowsDirectoryW(szWindows, ARRAYSIZE(szWindows));

    if (cch == 0 || cch >= ARRAYSIZE(szWindows))
        return FALSE;

    Str_Copy(szCommand, ARRAYSIZE(szCommand), L"\"");
    Str_Cat(szCommand, ARRAYSIZE(szCommand), szWindows);
    Str_Cat(szCommand, ARRAYSIZE(szCommand), L"\\hh.exe\" \"");
    Str_Cat(szCommand, ARRAYSIZE(szCommand), s_szFile);
    Str_Cat(szCommand, ARRAYSIZE(szCommand), L"\"");
    return g_sysint.StartCommand(szCommand);
}

void Help_ShowTopics(HWND hwndOwner)
{
    HWND hwndOpen = FindWindowW(c_szViewerClass, Str_Load(IDS_HELPTITLE));

    if (hwndOpen != NULL)
    {
        g_sysint.SwitchTo(hwndOpen);
        return;
    }

    if (FindHelpFile())
    {
        TakeOffDownloadMark();
        if (StartViewer())
            return;
    }

    Help_ShowKeys(hwndOwner);
}
