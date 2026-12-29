/*
 * LOGON.C
 *   What Windows starts when the user signs in.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "logon.h"
#include "itemops.h"
#include "settings.h"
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

static WCHAR s_szMovedTo[MAX_PATH];

void Logon_MoveTo(const WCHAR *pszFolder)
{
    Str_Copy(s_szMovedTo, ARRAYSIZE(s_szMovedTo), pszFolder != NULL ? pszFolder : L"");
}

BOOL Logon_GetProgram(WCHAR *pszOut, UINT cchOut)
{
    DWORD cch;

    if (s_szMovedTo[0] != L'\0')
        return Path_Join(pszOut, cchOut, s_szMovedTo, L"pmshell.exe");
    cch = GetModuleFileNameW(NULL, pszOut, cchOut);

    return cch != 0 && cch < cchOut;
}

BOOL Logon_GetCommand(BOOL fShell, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szFile[MAX_PATH];

    if (!Logon_GetProgram(szFile, ARRAYSIZE(szFile) - 2))
        return FALSE;

    PathQuoteSpacesW(szFile);
    Str_Copy(pszOut, cchOut, szFile);
    if (fShell)
        Str_Cat(pszOut, cchOut, L" " LOGON_SHELLSWITCH);
    return TRUE;
}

/* "pmshell", typed in the Run dialog or in Task Manager, starts this one. */
static void TakeRunName(void)
{
    WCHAR szFile[MAX_PATH];

    if (Logon_GetProgram(szFile, ARRAYSIZE(szFile)))
        g_sysint.SetRunName(szFile);
}

BOOL Logon_CanBeShell(void)
{
    OSVERSIONINFOEXW vi;
    DWORDLONG dwlMask = VerSetConditionMask(0, VER_MAJORVERSION, VER_GREATER_EQUAL);

    ZeroMemory(&vi, sizeof(vi));
    vi.dwOSVersionInfoSize = sizeof(vi);
    vi.dwMajorVersion = 5;
    vi.dwMinorVersion = 1;

    return VerifyVersionInfoW(&vi, VER_MAJORVERSION | VER_MINORVERSION,
        VerSetConditionMask(dwlMask, VER_MINORVERSION, VER_GREATER_EQUAL));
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

    return Logon_GetCommand(TRUE, szCommand, ARRAYSIZE(szCommand)) && g_sysint.SetShell(szCommand);
}

static BOOL s_fHasFolders;

BOOL Logon_HasFolders(void)
{
    return s_fHasFolders;
}

void Logon_TakeFolders(void)
{
    WCHAR szFileManager[MAX_PATH];
    BOOL fOurs = Items_IsFileManagerChosen(szFileManager, ARRAYSIZE(szFileManager));

    s_fHasFolders = g_sysint.SetFolderOpener(fOurs ? szFileManager : NULL) && fOurs;
}

void Logon_TakeNames(void)
{
    TakeRunName();
    Logon_TakeFolders();
    g_sysint.SetArchives(TRUE);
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

/* Makes the shortcut in the Startup group, or takes it away. */
static BOOL SetStartupShortcut(const WCHAR *pszLinkFile, BOOL fWanted)
{
    WCHAR szProgram[MAX_PATH];

    if (fWanted)
        return Logon_GetCommand(FALSE, szProgram, ARRAYSIZE(szProgram)) && Shortcut_Create(pszLinkFile, szProgram);

    return DeleteFileW(pszLinkFile) || GetLastError() == ERROR_FILE_NOT_FOUND;
}

BOOL Logon_SetChoice(LOGONCHOICE choice)
{
    WCHAR szLinkFile[MAX_PATH];
    WCHAR szShell[MAX_PATH + 16];
    BOOL fHadShell = g_sysint.GetShell(szShell, ARRAYSIZE(szShell));

    /* Without that folder there is no shortcut to take away, and Explorer can still be chosen. */
    BOOL fHasFolder = GetStartupShortcut(szLinkFile, ARRAYSIZE(szLinkFile));

    if (!fHasFolder && choice == LOGON_PMSHELL)
        return FALSE;

    if (choice == LOGON_SHELL ? !Logon_SetShell() : !g_sysint.SetShell(NULL))
        return FALSE;

    /* The shortcut last: the shell can be put back as it was, a shortcut of the user's own could not. */
    if (fHasFolder && !SetStartupShortcut(szLinkFile, choice == LOGON_PMSHELL))
    {
        g_sysint.SetShell(fHadShell && szShell[0] != L'\0' ? szShell : NULL);
        return FALSE;
    }

    /* As the shell, PMShell takes them once it is up. */
    g_sysint.SetFolderOpener(NULL);
    g_sysint.SetArchives(FALSE);
    s_fHasFolders = FALSE;

    if (choice == LOGON_EXPLORER)
        g_sysint.SetRunName(NULL);
    else
        TakeRunName();

    return TRUE;
}
