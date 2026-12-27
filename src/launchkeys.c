/*
 * LAUNCHKEYS.C
 *   The keys of some keyboards that start a program.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "launchkeys.h"
#include "itemops.h"
#include "search.h"
#include "sysint.h"

static const struct {
    UINT         uCommand;      /* APPCOMMAND_* */
    const WCHAR *pszKind;       /* what its program opens, or NULL */
    const WCHAR *pszElse;       /* if the user has none for it */
} c_aKeys[] = {
    { 7,  L"http",   L"iexplore.exe" },     /* the browser's home page */
    { 15, L"mailto", L"mailto:" },
    { 16, L".mp3",   L"wmplayer.exe" },
    { 18, NULL,      L"calc.exe" },
};

#define COMMAND_SEARCH      5
#define COMMAND_MYCOMPUTER  17

BOOL LaunchKeys_FindProgram(const WCHAR *pszKind, WCHAR *pszOut, UINT cchOut)
{
    /* For what a Store app opens Windows names one of these, which are of no use without a file. */
    static const WCHAR *const c_apszNone[] = { L"OpenWith.exe", L"LaunchWinApp.exe", L"rundll32.exe" };
    DWORD cch = cchOut;
    UINT i;

    if (AssocQueryStringW(0, ASSOCSTR_EXECUTABLE, pszKind, NULL, pszOut, &cch) != S_OK || !PathFileExistsW(pszOut))
        return FALSE;

    for (i = 0; i < ARRAYSIZE(c_apszNone); i++)
    {
        if (lstrcmpiW(PathFindFileNameW(pszOut), c_apszNone[i]) == 0)
            return FALSE;
    }

    return TRUE;
}

BOOL LaunchKeys_On(UINT uCommand)
{
    WCHAR szProgram[MAX_PATH];
    UINT i;

    if (uCommand == COMMAND_SEARCH)
    {
        Search_Show();
        return TRUE;
    }

    if (uCommand == COMMAND_MYCOMPUTER)
    {
        Items_OpenFolders(NULL);
        return TRUE;
    }

    for (i = 0; i < ARRAYSIZE(c_aKeys); i++)
    {
        if (c_aKeys[i].uCommand != uCommand)
            continue;

        if (c_aKeys[i].pszKind != NULL && g_sysint.FindProgram(c_aKeys[i].pszKind, szProgram, ARRAYSIZE(szProgram)))
            g_sysint.Launch(NULL, szProgram, FALSE);
        else
            g_sysint.Launch(NULL, c_aKeys[i].pszElse, FALSE);
        return TRUE;
    }

    return FALSE;
}
