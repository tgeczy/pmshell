/********************************************************************

   wflabels.h

   The labels of the drives, for the drive bar.

   A disk that sleeps, or a reader with nothing in it, can take seconds
   to answer. So each drive is read on a thread of its own, and nobody
   waits for it: the label is there when the drive has told it.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* To the drive bar, from the thread that has read a label; lParam is for LabelsStore. */
#define FS_LABELREAD    (WM_USER+0x130)

/* Reads the labels of all drives again. Drives in the network are not read: they have the name of the share. */
VOID LabelsRead(HWND hwndDrives);

/* What FS_LABELREAD brought. TRUE if the label of the drive *pDrive is another one now. */
BOOL LabelsStore(HWND hwndDrives, LPARAM lParam, DRIVE *pDrive);

/*
 * FALSE if nothing is known: not read yet, no disc in it, no connection.
 * TRUE with an empty text is a drive that has no label.
 */
BOOL LabelsGet(DRIVE drive, LPWSTR pszLabel, INT cchLabel);

/* The room that the labels take on the drive bar, beside the letter; 0 if there are none. */
INT LabelsWidth(HDC hdc);
