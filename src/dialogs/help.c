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
#include "workspaces.h"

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

/* ---- The help file ---- */

static const struct {
    UINT idCommand;
    const WCHAR *pszPage;
} c_aPages[] = {
    { IDM_FILE_NEW_GROUP,     L"create_group.htm" },
    { IDM_FILE_NEW_ITEM,      L"create_item.htm" },
    { IDM_FILE_PASTE,         L"paste_items.htm" },
    { IDM_FILE_OPEN,          L"start_group.htm" },
    { IDM_FILE_OPENADMIN,     L"admin.htm" },
    { IDM_FILE_OPENMIN,       L"start_group.htm" },
    { IDM_FILE_MOVE,          L"move_item.htm" },
    { IDM_FILE_COPY,          L"copy_item.htm" },
    { IDM_FILE_RENAME,        L"change_properties.htm" },
    { IDM_FILE_DELETE,        L"delete_item.htm" },
    { IDM_FILE_NUMBER,        L"number_key.htm" },
    { IDM_FILE_PROPS,         L"change_properties.htm" },
    { IDM_FILE_RENAMEGROUP,   L"rename_group.htm" },
    { IDM_FILE_DELETEGROUP,   L"delete_group.htm" },
    { IDM_FILE_GROUPICON,     L"group_icon.htm" },
    { IDM_FILE_GROUPCOLOR,    L"group_color.htm" },
    { IDM_FILE_IMPORT,        L"import_groups.htm" },
    { IDM_FILE_EXPORT,        L"export_groups.htm" },
    { IDM_FILE_FIND,          L"find.htm" },
    { IDM_FILE_RUN,           L"start_run.htm" },
    { IDM_FILE_FILEMANAGER,   L"filemanager.htm" },
    { IDM_FILE_REFRESH,       L"keys.htm" },
    { IDM_FILE_EXIT,          L"leave.htm" },
    { IDM_FILE_EXITWINDOWS,   L"leave.htm" },
    { IDM_OPTIONS_MINONRUN,   L"settings.htm" },
    { IDM_OPTIONS_SAVEONEXIT, L"settings.htm" },
    { IDM_OPTIONS_SAVENOW,    L"settings.htm" },
    { IDM_OPTIONS_SETTINGS,   L"settings.htm" },
    { IDM_WINDOW_GROUPS,      L"arrange_groups.htm" },
    { IDM_WINDOW_NEXT,        L"arrange_groups.htm" },
    { IDM_WINDOW_PREVIOUS,    L"arrange_groups.htm" },
    { IDM_WINDOW_CASCADE,     L"arrange_groups.htm" },
    { IDM_WINDOW_TILE,        L"arrange_groups.htm" },
    { IDM_WINDOW_ARRANGEICONS, L"arrange_icons.htm" },
    { IDM_WINDOW_NEWDESK,     L"virtual_desktops.htm" },
    { IDM_ITEMS_NAME,         L"arrange_items.htm" },
    { IDM_ITEMS_NAMEBACK,     L"arrange_items.htm" },
    { IDM_ITEMS_OPENED,       L"arrange_items.htm" },
    { IDM_ITEMS_OWN,          L"arrange_items.htm" },
    { IDM_ITEMS_UP,           L"arrange_items.htm" },
    { IDM_ITEMS_DOWN,         L"arrange_items.htm" },
    { IDM_WORKSPACE_NEW,      L"workspaces.htm" },
    { IDM_WORKSPACE_GROUPS,   L"workspaces.htm" },
    { IDM_WORKSPACE_RENAME,   L"workspaces.htm" },
    { IDM_WORKSPACE_DELETE,   L"workspaces.htm" },
    { IDM_WORKSPACE_ORDER,    L"workspaces.htm" },
    { IDM_HELP_KEYS,          L"keys.htm" },
    { IDM_HELP_TOPICS,        L"welcome.htm" },
    { IDM_HELP_UPDATE,        L"update.htm" },
    { IDM_HELP_RESTART,       L"way_back.htm" },
    { IDM_HELP_ABOUT,         L"welcome.htm" },
};

const WCHAR *Help_GetPage(UINT idCommand)
{
    UINT i;

    if (idCommand >= IDM_WORKSPACE_FIRST && idCommand < IDM_WORKSPACE_FIRST + WORKSPACES_MAX)
        return L"workspaces.htm";
    if (idCommand >= IDM_WINDOW_CHILDSTART && idCommand <= IDM_WINDOW_CHILDEND)
        return L"arrange_groups.htm";

    for (i = 0; i < ARRAYSIZE(c_aPages); i++)
    {
        if (c_aPages[i].idCommand == idCommand)
            return c_aPages[i].pszPage;
    }
    return NULL;
}

static BOOL StartViewer(const WCHAR *pszPage)
{
    WCHAR szCommand[2 * MAX_PATH + 32];

    return (s_szFile[0] != L'\0' || Viewer_GetBook(L"pmshell.chm", s_szFile, ARRAYSIZE(s_szFile))) &&
        Viewer_GetCommand(s_szFile, pszPage, szCommand, ARRAYSIZE(szCommand)) && g_sysint.StartCommand(szCommand);
}

void Help_ShowTopics(HWND hwndOwner)
{
    HWND hwndOpen = Viewer_FindOpen(Str_Load(IDS_HELPTITLE));

    if (hwndOpen != NULL)
        Desks_SwitchTo(hwndOpen);
    else if (!StartViewer(NULL))
        Help_ShowKeys(hwndOwner);
}

void Help_ShowCommand(HWND hwndOwner, UINT idCommand)
{
    const WCHAR *pszPage = Help_GetPage(idCommand);
    HWND hwndOpen = Viewer_FindOpen(Str_Load(IDS_HELPTITLE));

    if (pszPage == NULL)
    {
        Help_ShowTopics(hwndOwner);
        return;
    }

    /* The viewer cannot be told to show another page; a new one takes its place. */
    if (hwndOpen != NULL)
        PostMessageW(hwndOpen, WM_CLOSE, 0, 0);
    if (!StartViewer(pszPage))
        Help_ShowKeys(hwndOwner);
}
