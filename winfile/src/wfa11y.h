/********************************************************************

   wfa11y.h

   What a screen reader needs from File Manager.

   File Manager paints its tree, its file lists and its drive bar
   itself and keeps no text in them, so a screen reader finds lines
   with nothing to say. This module answers for them, through the
   annotation service of Active Accessibility. How they look and work
   does not change.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Registers File Manager's own name for the system's list box, and is
 * called before the first window is made. The control stays the
 * system's. The name matters: a screen reader that knows "ListBox"
 * takes a painted one without text for a lost cause and reads the
 * screen instead of asking.
 */
BOOL A11yRegisterListClass(HINSTANCE hInstance, LPCWSTR pszClass);

/* Reads from winfile.ini whether places such as "3 of 20" are told. */
VOID A11yReadSettings(VOID);

/*
 * The place of an item, "3 of 20", behind its name. Some screen readers can
 * count by themselves, and then it is heard twice: the user can switch it off.
 */
BOOL A11yTellsPlaces(VOID);
VOID A11yTellPlaces(BOOL bTell);

/* Answers for a tree or a list of files from now on. */
VOID A11yDescribeList(HWND hwndLB);

/* Answers for the drive bar from now on. */
VOID A11yDescribeDriveBar(HWND hwndDrives);

/* Call before a window that is described goes away. */
VOID A11yForget(HWND hwnd);

/* Says that the line iItem of the tree was opened or closed. */
VOID A11yTreeItemChanged(HWND hwndLB, INT iItem);

/*
 * Adds a line to what is chosen. LB_SETSEL would also tell of the line, as if
 * the keyboard came to it once more.
 */
VOID A11ySelectQuietly(HWND hwndLB, INT iItem);

/*
 * Chooses the line the keyboard is on if none is chosen: Enter would do
 * nothing. bComing says that the keyboard is not there yet but on its way: a
 * screen reader that meets the line before it is chosen says it twice.
 */
VOID A11yChooseLine(HWND hwndLB, BOOL bComing);

/*
 * The keyboard is to go into the list of files, but they are still being read:
 * then it waits in front of the list, until A11yFilesCame or for a third of a
 * second. Each line on the way there would be read out. FALSE if there is
 * nothing to wait for.
 */
BOOL A11yWaitForFiles(HWND hwndDir);
VOID A11yFilesCame(HWND hwndDir);

/* Has a screen reader read out a text on the way, such as a result, while the keyboard is elsewhere. */
VOID A11yTell(HWND hwndText);

/* Says that a line of the file list has another name now: the keyboard went to another column of it. */
VOID A11yLineChanged(HWND hwndLB, INT iItem);

/* Says that the arrow keys went to another drive on the drive bar. */
VOID A11yDriveChanged(HWND hwndDrives);

#ifdef __cplusplus
}
#endif
