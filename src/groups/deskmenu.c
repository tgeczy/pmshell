/*
 * DESKMENU.C
 *   Has File Manager show the menu of the desktop.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "deskmenu.h"
#include "dialogs.h"
#include "frontpass.h"
#include "itemops.h"
#include "sysint.h"
#include "util.h"

void DeskMenu_Show(HWND hwndOwner, POINT pt)
{
    WCHAR szManager[MAX_PATH];
    WCHAR szCommand[MAX_PATH + 64];

    if (Items_GetFileManager(szManager, ARRAYSIZE(szManager)))
    {
        /* "\"C:\PMShell\winfile.exe\" /desktopmenu 120 80" */
        wnsprintfW(szCommand, ARRAYSIZE(szCommand), L"\"%s\" /desktopmenu %d %d", szManager, pt.x, pt.y);
        FrontPass_Give();
        if (g_sysint.StartCommand(szCommand))
            return;
    }
    Msg_Show(hwndOwner, IDS_DESKMENU_FAILED, NULL, NULL, MB_OK | MB_ICONEXCLAMATION);
}
