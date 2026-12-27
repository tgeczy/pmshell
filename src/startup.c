/*
 * STARTUP.C
 *   Starting the programs that start with Windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "startup.h"
#include "startmenu.h"
#include "sysint.h"
#include "util.h"

#define COMMAND_MAX     1024

static void RunKeys(void)
{
    WCHAR szCommand[COMMAND_MAX];
    UINT i;

    for (i = 0; g_sysint.GetRunCommand(i, szCommand, ARRAYSIZE(szCommand)); i++)
    {
        if (szCommand[0] != L'\0')
            g_sysint.StartCommand(szCommand);
    }
}

static void RunFolder(BOOL fCommon)
{
    const DWORD dwNotItems = FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM;
    WCHAR szFolder[MAX_PATH];
    WCHAR szPath[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;

    if (!StartMenu_GetStartupFolder(fCommon, szFolder, ARRAYSIZE(szFolder)))
        return;

    Path_Join(szPath, ARRAYSIZE(szPath), szFolder, L"*");
    hFind = FindFirstFileW(szPath, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do
    {
        if ((fd.dwFileAttributes & dwNotItems) == 0 && g_sysint.IsStartupItemOn(fCommon, fd.cFileName))
        {
            /* Cut short, it could be the path of another program, one that is switched off. */
            if (Path_Join(szPath, ARRAYSIZE(szPath), szFolder, fd.cFileName))
                g_sysint.Launch(NULL, szPath, FALSE);
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

void Startup_RunAll(void)
{
    RunKeys();
    RunFolder(TRUE);
    RunFolder(FALSE);
}
