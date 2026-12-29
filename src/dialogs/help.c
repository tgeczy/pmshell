/*
 * HELP.C
 *   The help file and the list of keys.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "help.h"
#include "desks.h"
#include "sysint.h"
#include "textdlg.h"
#include "util.h"
#include "viewer.h"

#define KEYS_CCH    8192

static WCHAR s_szFile[MAX_PATH];

void Help_SetFile(const WCHAR *pszFile)
{
    Str_Copy(s_szFile, ARRAYSIZE(s_szFile), pszFile);
}

void Help_ShowKeys(HWND hwndOwner)
{
    WCHAR *pszAll = (WCHAR *)Mem_Alloc(KEYS_CCH * sizeof(WCHAR));

    if (pszAll == NULL)
        return;

    Str_Copy(pszAll, KEYS_CCH, Str_Load(IDS_KEYS));
    Str_Cat(pszAll, KEYS_CCH, Str_Load(IDS_KEYS_SHELL));
    TextDlg_Show(g_hInst, hwndOwner, DLG_KEYS, pszAll, NULL, NULL, NULL);
    Mem_Free(pszAll);
}

void Help_ShowTopics(HWND hwndOwner)
{
    WCHAR szCommand[2 * MAX_PATH + 32];
    HWND hwndOpen = Viewer_FindOpen(Str_Load(IDS_HELPTITLE));

    if (hwndOpen != NULL)
    {
        Desks_SwitchTo(hwndOpen);
        return;
    }

    if ((s_szFile[0] != L'\0' || Viewer_GetBook(L"pmshell.chm", s_szFile, ARRAYSIZE(s_szFile))) &&
        Viewer_GetCommand(s_szFile, NULL, szCommand, ARRAYSIZE(szCommand)) && g_sysint.StartCommand(szCommand))
        return;

    Help_ShowKeys(hwndOwner);
}
