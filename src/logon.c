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
#include "sysint.h"
#include "util.h"

static BOOL GetStartupShortcut(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szFolder[MAX_PATH];

    if (!StartMenu_GetStartupFolder(FALSE, szFolder, ARRAYSIZE(szFolder)))
        return FALSE;

    Path_Join(pszOut, cchOut, szFolder, L"PMShell.lnk");
    return TRUE;
}

/* This program's own file, in quotes if it needs them. */
static BOOL GetOwnCommand(WCHAR *pszOut, UINT cchOut)
{
    DWORD cch = GetModuleFileNameW(NULL, pszOut, cchOut);

    if (cch == 0 || cch >= cchOut)
        return FALSE;

    PathQuoteSpacesW(pszOut);
    return TRUE;
}

BOOL Logon_CanBeShell(void)
{
    OSVERSIONINFOEXW vi;

    ZeroMemory(&vi, sizeof(vi));
    vi.dwOSVersionInfoSize = sizeof(vi);
    vi.dwMajorVersion = 6;

    return VerifyVersionInfoW(&vi, VER_MAJORVERSION, VerSetConditionMask(0, VER_MAJORVERSION, VER_GREATER_EQUAL));
}

BOOL Logon_IsOnFixedDrive(void)
{
    WCHAR szPath[MAX_PATH];

    if (GetModuleFileNameW(NULL, szPath, ARRAYSIZE(szPath)) == 0 || !PathStripToRootW(szPath))
        return FALSE;

    return GetDriveTypeW(szPath) == DRIVE_FIXED;
}

BOOL Logon_SetShell(void)
{
    WCHAR szCommand[MAX_PATH + 16];

    if (!GetOwnCommand(szCommand, MAX_PATH))
        return FALSE;

    Str_Cat(szCommand, ARRAYSIZE(szCommand), L" " LOGON_SHELLSWITCH);
    return g_sysint.SetShell(szCommand);
}

LOGONCHOICE Logon_GetChoice(void)
{
    WCHAR szText[MAX_PATH + 16];

    if (g_sysint.GetShell(szText, ARRAYSIZE(szText)) && StrStrIW(szText, LOGON_SHELLSWITCH) != NULL)
        return LOGON_SHELL;

    if (GetStartupShortcut(szText, MAX_PATH) && PathFileExistsW(szText))
        return LOGON_PMSHELL;

    return LOGON_EXPLORER;
}

BOOL Logon_SetChoice(LOGONCHOICE choice)
{
    WCHAR szLinkFile[MAX_PATH];
    WCHAR szProgram[MAX_PATH];

    if (choice == LOGON_SHELL ? !Logon_SetShell() : !g_sysint.SetShell(NULL))
        return FALSE;

    if (!GetStartupShortcut(szLinkFile, ARRAYSIZE(szLinkFile)))
        return FALSE;

    if (choice != LOGON_PMSHELL)
        return DeleteFileW(szLinkFile) || GetLastError() == ERROR_FILE_NOT_FOUND;

    return GetOwnCommand(szProgram, ARRAYSIZE(szProgram)) && Shortcut_Create(szLinkFile, szProgram);
}
