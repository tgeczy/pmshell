/********************************************************************

   wfneticon.h

   The icon beside the clock that is there while files go to or from a server.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Puts it there, or gives it other words. hwnd gets uMsg when it is used; NetIconIsClick says whether that is meant. */
VOID NetIconShow(HWND hwnd, UINT uMsg, LPCWSTR pszWords);
BOOL NetIconIsClick(LPARAM lParam);

/* A note from it. */
VOID NetIconTell(LPCWSTR pszTitle, LPCWSTR pszText, BOOL bError);
VOID NetIconHide(VOID);

/* TRUE for the message that tells of a new taskbar, and the icon is put there again. */
BOOL NetIconIsNewBar(UINT uMsg);
