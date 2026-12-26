/*
 * LOGON.C
 *   What Windows starts when the user signs in.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "logon.h"
#include "shortcut.h"
#include "startmenu.h"
#include "util.h"

static BOOL GetStartupShortcut(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szFolder[MAX_PATH];

    if (!StartMenu_GetStartupFolder(szFolder, ARRAYSIZE(szFolder)))
        return FALSE;

    Path_Join(pszOut, cchOut, szFolder, L"PMShell.lnk");
    return TRUE;
}

LOGONCHOICE Logon_GetChoice(void)
{
    WCHAR szLinkFile[MAX_PATH];

    if (GetStartupShortcut(szLinkFile, ARRAYSIZE(szLinkFile)) && PathFileExistsW(szLinkFile))
        return LOGON_PMSHELL;

    return LOGON_EXPLORER;
}

BOOL Logon_SetChoice(LOGONCHOICE choice)
{
    WCHAR szLinkFile[MAX_PATH];
    WCHAR szProgram[MAX_PATH];

    if (!GetStartupShortcut(szLinkFile, ARRAYSIZE(szLinkFile)))
        return FALSE;

    if (choice == LOGON_EXPLORER)
        return DeleteFileW(szLinkFile) || GetLastError() == ERROR_FILE_NOT_FOUND;

    if (GetModuleFileNameW(NULL, szProgram, ARRAYSIZE(szProgram)) == 0)
        return FALSE;

    PathQuoteSpacesW(szProgram);
    return Shortcut_Create(szLinkFile, szProgram);
}
