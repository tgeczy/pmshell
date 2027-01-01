/*
 * NEWITEMDLG.H
 *   "New Program Item", with what Program Manager asked for: the name, the
 *   command line, the working directory, a shortcut key, run minimized,
 *   and the icon.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define NEWITEM_COMMAND_CCH     1024

typedef struct NEWITEM {
    WCHAR szName[MAX_PATH];
    WCHAR szCommand[NEWITEM_COMMAND_CCH];
    WCHAR szFolder[MAX_PATH];       /* "" is the folder of the program */
    WORD  wKey;                     /* as in a shortcut; 0 is none */
    BOOL  fMinimized;
    WCHAR szIconFile[MAX_PATH];     /* "" is the icon of the program */
    int   iIcon;
} NEWITEM;

/* FALSE if the user gave up. What is in the command line before is shown there. */
BOOL NewItemDlg_Show(HWND hwndOwner, NEWITEM *pNew);
