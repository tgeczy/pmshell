/********************************************************************

   wfpair.h

   Two folders side by side, to copy from one to the other.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Ctrl+2, and the command on the View menu: puts this window and another one side by side, or ends that. */
VOID PairToggle(HWND hwndActive);

/*
 * Ctrl+1: one folder again. The first window is as it was before, and is the one the user is in. The
 * second goes if it was opened for this; if it was there already, it is where it was.
 */
VOID PairEnd(VOID);

/*
 * What Ctrl+2 begins with, on the settings: the two windows used last, or the folder the user is in, twice.
 * With only one window open it is always the second.
 */
VOID PairFillChoice(HWND hwndCombo);
VOID PairSaveChoice(HWND hwndCombo);

/* F6 and Shift+F6 go through the trees and the files of both. TRUE if the message was that, and has been dealt with. */
BOOL PairOnMessage(PMSG pMsg);

/* The main window has another size. */
VOID PairPlace(VOID);

/* The mark on the menu. */
VOID PairMenu(HMENU hmenu);

/* When files are copied or moved out of one of them, the field for where to has the other folder in it already. */
VOID PairFillTo(HWND hwndEdit, HWND hwndActive);
