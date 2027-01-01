/********************************************************************

   wfnetlocal.h

   The right half of the Network window: a folder of this PC beside that of
   the server. It only shows, and says what is selected; what goes from one
   to the other is for wfnetwork.c.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Of the dialog, which has the controls IDC_NET_... and IDC_LOCAL_... ; on or off as it was the last time. */
VOID NetLocalInit(HWND hwnd);

BOOL NetLocalIsOn(VOID);
VOID NetLocalTurn(BOOL bOn);

BOOL NetLocalHasKeyboard(VOID);

/* The folder, or "" if the drives are shown. */
LPCWSTR NetLocalFolder(VOID);

/* What is selected: paths, each with a zero at its end and one more at the end of all. For LocalFree; NULL if nothing. */
LPWSTR NetLocalChosen(VOID);
BOOL NetLocalIsChosen(VOID);

/* Enter: into a folder, or opens a file. */
VOID NetLocalEnter(VOID);
VOID NetLocalUp(VOID);
VOID NetLocalSelectAll(VOID);

/* Something has come there: if it is in this folder, it gets its line. What is selected stays selected. */
VOID NetLocalCame(LPCWSTR pszPath);

/* Reads it again; the line stays where it is. */
VOID NetLocalRefresh(VOID);

/* A click beside the lines takes the selection away: there is always one. */
VOID NetLocalKeepLine(VOID);
