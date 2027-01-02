/********************************************************************

   wfbook.c

   The help and the list of keys.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfbook.h"
#include "wfhelp.h"
#include "../../src/dialogs/textdlg.h"
#include "../../src/dialogs/viewer.h"

#include <shlwapi.h>

#define KEYS_CCH    8192
#define LINE_CCH    256

/* ---- The book ---- */

/* The page for a command, by the menu it is in. */
static LPCWSTR
PageOfCommand(UINT idm)
{
   static const LPCWSTR s_apszPages[] = { NULL, L"files.htm", L"disk.htm", L"tree.htm", L"view.htm", L"options.htm" };

   switch (idm) {
   case IDM_GOTODIR:
   case IDM_INDEXONLAUNCH:
      return L"goto.htm";

   case IDM_NETWORK:
      return L"network.htm";

   case IDM_OPEN:
   case IDM_EDIT:
   case IDM_RUN:
      return L"open.htm";

   case IDM_MOVE:
   case IDM_COPY:
   case IDM_COPYTOCLIPBOARD:
   case IDM_CUTTOCLIPBOARD:
   case IDM_PASTE:
      return L"copy.htm";

   case IDM_SYMLINK:
   case IDM_HARDLINK:
      return L"links.htm";

   case IDM_SELECT:
   case IDM_MARKMODE:
      return L"select.htm";

   case IDM_PAIR:
   case IDM_ONEFOLDER:
      return L"panes.htm";

   case IDM_SEARCH:
      return L"search.htm";

   case IDM_BYNAME:
   case IDM_BYTYPE:
   case IDM_BYSIZE:
   case IDM_BYDATE:
   case IDM_BYFDATE:
   case IDM_SORTALL:
   case IDM_FILESFIRST:
      return L"sort.htm";

   case IDM_COLUMNSARRANGE:
   case IDM_COLUMNSUSUAL:
      return L"columns.htm";

   case IDM_HELPKEYS:
      return L"keys.htm";
   }

   if (idm / 100 < ARRAYSIZE(s_apszPages))
      return s_apszPages[idm / 100];
   return idm / 100 == IDM_WINDOW + 1 ? L"windows.htm" : NULL;
}

static LPCWSTR
PageOf(DWORD dwHelpContext)
{
   if (dwHelpContext <= IDH_HELPFIRST)
      return NULL;
   if (dwHelpContext >= IDH_SYSMENU)
      return dwHelpContext == IDH_SYSMENU || dwHelpContext == IDH_SYSMENUCHILD ? L"windows.htm" : L"files.htm";
   return PageOfCommand(dwHelpContext - IDH_HELPFIRST);
}

static BOOL
Run(LPWSTR pszCommand)
{
   STARTUPINFO si;
   PROCESS_INFORMATION pi;

   ZeroMemory(&si, sizeof(si));
   si.cb = sizeof(si);
   if (!CreateProcess(NULL, pszCommand, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
      return FALSE;

   CloseHandle(pi.hThread);
   CloseHandle(pi.hProcess);
   return TRUE;
}

VOID
BookShow(HWND hwndOwner, DWORD dwHelpContext)
{
   WCHAR szBook[MAX_PATH], szCommand[2 * MAX_PATH + 64];
   LPCWSTR pszPage = PageOf(dwHelpContext);
   HWND hwndOpen = Viewer_FindOpen(L"File Manager Help");

   if (hwndOpen && !pszPage) {
      if (IsIconic(hwndOpen))
         ShowWindow(hwndOpen, SW_RESTORE);
      SetForegroundWindow(hwndOpen);
      return;
   }

   if (Viewer_GetBook(L"winfile.chm", szBook, COUNTOF(szBook)) &&
      Viewer_GetCommand(szBook, pszPage, szCommand, COUNTOF(szCommand)) && Run(szCommand)) {

      /* The viewer cannot be told to turn to another page; the new one takes its place. */
      if (hwndOpen)
         PostMessage(hwndOpen, WM_CLOSE, 0, 0);
      return;
   }

   BookShowKeys(hwndOwner);
}

/* ---- The keys ---- */

/* "&Goto Directory..." is "Goto Directory", and so is a name with its letter in brackets behind it, as in Japanese. */
static VOID
CleanName(LPWSTR pszName)
{
   LPWSTR pszFrom = pszName, pszTo = pszName;

   while (*pszFrom) {
      if (pszFrom[0] == L'(' && pszFrom[1] == L'&' && pszFrom[2] && pszFrom[3] == L')')
         pszFrom += 4;
      else if (pszFrom[0] == L'&' && pszFrom[1])
         pszFrom++;
      else
         *pszTo++ = *pszFrom++;
   }
   *pszTo = CHAR_NULL;
   StrTrimW(pszName, L" .");
}

static VOID
AddKeysOf(HMENU hmenu, LPWSTR pszAll)
{
   WCHAR szItem[LINE_CCH], szLine[LINE_CCH + 8];
   LPWSTR pszKey;
   INT i;

   for (i = 0; i < GetMenuItemCount(hmenu); i++) {

      if (GetSubMenu(hmenu, i))
         AddKeysOf(GetSubMenu(hmenu, i), pszAll);

      if (!GetMenuString(hmenu, i, szItem, COUNTOF(szItem), MF_BYPOSITION))
         continue;

      pszKey = StrChrW(szItem, L'\t');
      if (!pszKey)
         continue;

      *pszKey++ = CHAR_NULL;
      CleanName(szItem);
      wnsprintfW(szLine, COUNTOF(szLine), L"%s: %s\n", pszKey, szItem);
      StrCatBuffW(pszAll, szLine, KEYS_CCH);
   }
}

VOID
BookShowKeys(HWND hwndOwner)
{
   LPWSTR pszAll = (LPWSTR)LocalAlloc(LPTR, KEYS_CCH * sizeof(WCHAR));
   WCHAR szCaption[64], szMore[1024];

   if (!pszAll)
      return;

   LoadString(hAppInstance, IDS_KEYSTITLE, szCaption, COUNTOF(szCaption));
   LoadString(hAppInstance, IDS_MOREKEYS, szMore, COUNTOF(szMore));
   AddKeysOf(GetMenu(hwndFrame), pszAll);
   StrCatBuffW(pszAll, szMore, KEYS_CCH);

   TextDlg_Show(hAppInstance, hwndOwner, KEYSDLG, pszAll, szCaption, szCaption, NULL);
   LocalFree(pszAll);
}
