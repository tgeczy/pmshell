/********************************************************************

   wfmenu.c

   "Open With..." and the menu that Windows has for a file.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#define COBJMACROS

#include "winfile.h"
#include "wfmenu.h"
#include "wfopenwith.h"
#include "../../src/apps/frontpass.h"

#include <shlobj.h>
#include <shlwapi.h>

#define SHELLCMD_FIRST  0x5000      /* above File Manager's own commands */
#define SHELLCMD_LAST   0x7FFF
#define FILES_MAX       1024

static const WCHAR c_szOwnerClass[] = L"WFS_MenuOwner";
/* The letter W is taken in the one, H in the other. */
static const WCHAR c_szOpenWith[] = L"Open &With";
static const WCHAR c_szOpenWithShort[] = L"Open Wit&h";

/* While a menu is up. The menus that programs add are drawn and filled through these. */
static IContextMenu  *s_pMenu;
static IContextMenu2 *s_pMenu2;
static IContextMenu3 *s_pMenu3;

/* ---- The files ---- */

VOID *MenuGetShellObject(HWND hwnd, REFIID riid)
{
   LPITEMIDLIST *ppidl;
   IShellFolder *pFolder = NULL;
   VOID *pObject = NULL;
   WCHAR szFile[MAXPATHLEN];
   WCHAR szFolder[MAXPATHLEN];
   WCHAR szFirstFolder[MAXPATHLEN];
   LPWSTR pszFiles = GetSelection(4, NULL);
   LPWSTR psz = pszFiles;
   BOOL fOneFolder = TRUE;
   UINT cFiles = 0;
   UINT i;

   ppidl = (LPITEMIDLIST *)LocalAlloc(LPTR, FILES_MAX * sizeof(*ppidl));

   while (ppidl != NULL && psz != NULL && fOneFolder && cFiles < FILES_MAX &&
      (psz = GetNextFile(psz, szFile, COUNTOF(szFile))) != NULL)
   {
      lstrcpyn(szFolder, szFile, COUNTOF(szFolder));
      PathRemoveFileSpec(szFolder);
      if (cFiles == 0)
         lstrcpyn(szFirstFolder, szFolder, COUNTOF(szFirstFolder));

      fOneFolder = lstrcmpi(szFolder, szFirstFolder) == 0 &&
         SUCCEEDED(SHParseDisplayName(szFile, NULL, &ppidl[cFiles], 0, NULL));
      if (fOneFolder)
         cFiles++;
   }

   /* Part of the files only would be worse than no menu. */
   if (fOneFolder && cFiles > 0 && (psz == NULL || cFiles < FILES_MAX) &&
      SUCCEEDED(SHBindToParent(ppidl[0], &IID_IShellFolder, (void **)&pFolder, NULL)))
   {
      LPCITEMIDLIST *ppidlNames = (LPCITEMIDLIST *)LocalAlloc(LPTR, cFiles * sizeof(*ppidlNames));

      if (ppidlNames != NULL)
      {
         for (i = 0; i < cFiles; i++)
            ppidlNames[i] = ILFindLastID(ppidl[i]);

         if (FAILED(IShellFolder_GetUIObjectOf(pFolder, hwnd, cFiles, ppidlNames, riid, NULL, &pObject)))
            pObject = NULL;
         LocalFree((HLOCAL)ppidlNames);
      }

      IShellFolder_Release(pFolder);
   }

   for (i = 0; i < cFiles; i++)
      CoTaskMemFree(ppidl[i]);

   LocalFree(ppidl);
   LocalFree(pszFiles);
   return pObject;
}

/* ---- The Windows menu ---- */

/* Programs mark their places with lines, some of them several at once. One line between two entries is enough. */
static VOID TidyLines(HMENU hmenu)
{
   BOOL fLineAfter = TRUE;    /* also below the last entry */
   INT i;

   for (i = GetMenuItemCount(hmenu) - 1; i >= 0; i--)
   {
      MENUITEMINFO mii;
      BOOL fLine;

      ZeroMemory(&mii, sizeof(mii));
      mii.cbSize = sizeof(mii);
      mii.fMask = MIIM_FTYPE;
      fLine = GetMenuItemInfo(hmenu, (UINT)i, TRUE, &mii) && (mii.fType & MFT_SEPARATOR);

      if (fLine && (fLineAfter || i == 0))
         DeleteMenu(hmenu, (UINT)i, MF_BYPOSITION);
      else
         fLineAfter = fLine;
   }
}

/* What File Manager has in its own words, above. "Open With" of Windows has a submenu as well, or not. */
static BOOL IsOurs(UINT id, LPCWSTR pszText)
{
   static const LPCWSTR apszVerbs[] = {
      L"open", L"opennew", L"opennewwindow", L"openas", L"cut", L"copy", L"paste", L"delete", L"rename", L"properties"
   };
   WCHAR szVerb[64] = L"";
   UINT i;

   if (id < SHELLCMD_FIRST || id > SHELLCMD_LAST)
      return FALSE;
   if (FAILED(IContextMenu_GetCommandString(s_pMenu, id - SHELLCMD_FIRST, GCS_VERBW, NULL, (LPSTR)szVerb, COUNTOF(szVerb))))
      return OpenWithIsNamed(pszText, hwndFrame);

   szVerb[COUNTOF(szVerb) - 1] = CHAR_NULL;
   for (i = 0; i < COUNTOF(apszVerbs); i++)
   {
      if (lstrcmpi(szVerb, apszVerbs[i]) == 0)
         return TRUE;
   }
   return FALSE;
}

/* The entry goes over with its submenu and picture, as the program made it. */
static VOID MoveEntry(HMENU hmenuFrom, HMENU hmenuTo)
{
   MENUITEMINFO mii;
   WCHAR szText[512] = L"";

   ZeroMemory(&mii, sizeof(mii));
   mii.cbSize = sizeof(mii);
   mii.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU | MIIM_DATA | MIIM_CHECKMARKS | MIIM_BITMAP | MIIM_STRING;
   mii.dwTypeData = szText;
   mii.cch = COUNTOF(szText);

   if (!GetMenuItemInfo(hmenuFrom, 0, TRUE, &mii) || (!(mii.fType & MFT_SEPARATOR) && IsOurs(mii.wID, szText)))
   {
      DeleteMenu(hmenuFrom, 0, MF_BYPOSITION);
      return;
   }

   mii.fState &= ~MFS_DEFAULT;
   RemoveMenu(hmenuFrom, 0, MF_BYPOSITION);
   InsertMenuItem(hmenuTo, (UINT)GetMenuItemCount(hmenuTo), TRUE, &mii);
}

static VOID TakeMenu(IContextMenu *pMenu)
{
   s_pMenu = pMenu;
   if (pMenu == NULL)
      return;

   if (FAILED(IContextMenu_QueryInterface(s_pMenu, &IID_IContextMenu3, (void **)&s_pMenu3)))
      s_pMenu3 = NULL;
   if (FAILED(IContextMenu_QueryInterface(s_pMenu, &IID_IContextMenu2, (void **)&s_pMenu2)))
      s_pMenu2 = NULL;
}

/*
 * All that Windows and other programs have for the files, below what File
 * Manager has: 7-Zip is one key away, as in Explorer. Programs write into
 * the registry what they add, and Windows gathers it here.
 */
static VOID AddShellMenu(HWND hwnd, HMENU hmenu)
{
   UINT uFlags = CMF_NORMAL | (GetKeyState(VK_SHIFT) < 0 ? CMF_EXTENDEDVERBS : 0);
   HMENU hmenuShell;

   TakeMenu(MenuGetShellObject(hwnd, &IID_IContextMenu));
   if (s_pMenu == NULL)
      return;

   hmenuShell = CreatePopupMenu();
   if (SUCCEEDED(IContextMenu_QueryContextMenu(s_pMenu, hmenuShell, 0, SHELLCMD_FIRST, SHELLCMD_LAST, uFlags)))
   {
      AppendMenu(hmenu, MF_SEPARATOR, 0, NULL);
      while (GetMenuItemCount(hmenuShell) > 0)
         MoveEntry(hmenuShell, hmenu);
      TidyLines(hmenu);
   }
   DestroyMenu(hmenuShell);
}

static VOID ReleaseShellMenu(VOID)
{
   if (s_pMenu3 != NULL)
      IContextMenu3_Release(s_pMenu3);
   if (s_pMenu2 != NULL)
      IContextMenu2_Release(s_pMenu2);
   if (s_pMenu != NULL)
      IContextMenu_Release(s_pMenu);

   s_pMenu3 = NULL;
   s_pMenu2 = NULL;
   s_pMenu = NULL;
}

static VOID InvokeShellCommand(HWND hwnd, UINT id, INT x, INT y)
{
   CMINVOKECOMMANDINFOEX ici;
   WCHAR szVerb[64] = L"";

   /* A new name is typed in File Manager's own dialog; Windows would want a list of its own for it. */
   if (hwndFrame != NULL && SUCCEEDED(IContextMenu_GetCommandString(s_pMenu, id, GCS_VERBW, NULL, (LPSTR)szVerb, COUNTOF(szVerb))) &&
      lstrcmpi(szVerb, L"rename") == 0)
   {
      PostMessage(hwndFrame, WM_COMMAND, IDM_RENAME, 0);
      return;
   }

   ZeroMemory(&ici, sizeof(ici));
   ici.cbSize = sizeof(ici);
   ici.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE;
   ici.hwnd = hwnd;
   ici.lpVerb = MAKEINTRESOURCEA(id);
   ici.lpVerbW = MAKEINTRESOURCEW(id);
   ici.nShow = SW_SHOWNORMAL;
   ici.ptInvoke.x = x;
   ici.ptInvoke.y = y;
   FrontPass_Give();
   IContextMenu_InvokeCommand(s_pMenu, (LPCMINVOKECOMMANDINFO)&ici);
}

/* ---- The menu's owner ---- */

static LRESULT CALLBACK OwnerWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
   LRESULT lResult = 0;

   if (uMsg == WM_INITMENUPOPUP && OpenWithFill((HMENU)wParam, hwnd))
      return 0;

   switch (uMsg)
   {
   case WM_INITMENUPOPUP:
   case WM_DRAWITEM:
   case WM_MEASUREITEM:
   case WM_MENUCHAR:
      if (s_pMenu3 != NULL && SUCCEEDED(IContextMenu3_HandleMenuMsg2(s_pMenu3, uMsg, wParam, lParam, &lResult)))
         return uMsg == WM_MENUCHAR ? lResult : uMsg == WM_INITMENUPOPUP ? 0 : TRUE;
      if (s_pMenu3 == NULL && s_pMenu2 != NULL && uMsg != WM_MENUCHAR &&
         SUCCEEDED(IContextMenu2_HandleMenuMsg(s_pMenu2, uMsg, wParam, lParam)))
         return uMsg == WM_INITMENUPOPUP ? 0 : TRUE;
      break;
   }

   return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

static HWND CreateOwner(HWND hwnd, LPCWSTR pszTitle)
{
   WNDCLASS wc;

   ZeroMemory(&wc, sizeof(wc));
   wc.lpfnWndProc = OwnerWndProc;
   wc.hInstance = hAppInstance;
   wc.lpszClassName = c_szOwnerClass;
   RegisterClass(&wc);

   return CreateWindow(c_szOwnerClass, pszTitle, WS_POPUP, 0, 0, 0, 0, hwnd, NULL, hAppInstance, NULL);
}

/* ---- For the rest of File Manager ---- */

BOOL MenuCheckFolder(LPCWSTR pszFolder)
{
   WCHAR szReason[512] = L"";
   DWORD dwAttrs = GetFileAttributes(pszFolder);
   DWORD dwError = dwAttrs == INVALID_FILE_ATTRIBUTES ? GetLastError() : ERROR_DIRECTORY;

   if (dwAttrs != INVALID_FILE_ATTRIBUTES && (dwAttrs & FILE_ATTRIBUTE_DIRECTORY))
      return TRUE;

   /* "The device is not ready", in the language of Windows. */
   FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, dwError, 0,
      szReason, COUNTOF(szReason), NULL);
   MessageBox(hwndFrame, szReason, pszFolder, MB_OK | MB_ICONEXCLAMATION | MB_SETFOREGROUND);
   return FALSE;
}

BOOL MenuIsLeftOut(LPCWSTR pszPattern, LPCWSTR pszName, DWORD dwShown, DWORD *pdwAttrs)
{
   WCHAR szPath[MAXPATHLEN];
   DWORD dwAttrs;

   lstrcpyn(szPath, pszPattern, COUNTOF(szPath));
   PathRemoveFileSpec(szPath);
   if (!PathAppend(szPath, pszName))
      return FALSE;

   dwAttrs = GetFileAttributes(szPath);
   if (dwAttrs == INVALID_FILE_ATTRIBUTES || !(dwAttrs & ATTR_DIR))
      return FALSE;

   if (dwAttrs & ATTR_REPARSE_POINT)
      dwAttrs |= ATTR_JUNCTION;
   *pdwAttrs = dwAttrs;
   return (dwAttrs & (ATTR_HS | ATTR_JUNCTION) & ~dwShown) != 0;
}

VOID MenuAddOpenWith(HMENU hmenu)
{
   if (GetMenuState(hmenu, IDM_OPENWITH, MF_BYCOMMAND) == (UINT)-1)
      OpenWithInsert(hmenu, c_szOpenWith);
}

VOID MenuOpenWith(HWND hwnd)
{
   WCHAR szFile[MAXPATHLEN];
   SHELLEXECUTEINFO sei;
   BOOL fFolder = FALSE;
   LPWSTR pszFiles = GetSelection(1 | 4, &fFolder);

   if (pszFiles != NULL && !fFolder && GetNextFile(pszFiles, szFile, COUNTOF(szFile)) != NULL)
   {
      ZeroMemory(&sei, sizeof(sei));
      sei.cbSize = sizeof(sei);
      sei.fMask = SEE_MASK_INVOKEIDLIST;
      sei.hwnd = hwnd;
      sei.lpVerb = L"openas";
      sei.lpFile = szFile;
      sei.nShow = SW_SHOWNORMAL;
      FrontPass_Give();
      ShellExecuteEx(&sei);
   }

   LocalFree(pszFiles);
}

DWORD MenuTrack(HMENU hmenu, INT x, INT y, HWND hwnd)
{
   HWND hwndOwner = CreateOwner(hwnd, NULL);
   HCURSOR hCursor;
   BOOL fFolder = FALSE;
   DWORD id;

   OpenWithInsert(hmenu, c_szOpenWithShort);
   LocalFree(GetSelection(1 | 4, &fFolder));
   if (fFolder)
      EnableMenuItem(hmenu, IDM_OPENWITH, MF_BYCOMMAND | MF_GRAYED);

   hCursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
   AddShellMenu(hwndOwner ? hwndOwner : hwnd, hmenu);
   SetCursor(hCursor);

   id = (DWORD)TrackPopupMenu(hmenu, TPM_LEFTALIGN | TPM_LEFTBUTTON | TPM_RETURNCMD, x, y, 0,
      hwndOwner ? hwndOwner : hwnd, NULL);

   if (id >= SHELLCMD_FIRST && id <= SHELLCMD_LAST)
   {
      if (s_pMenu != NULL)
         InvokeShellCommand(hwndFrame, id - SHELLCMD_FIRST, x, y);
      id = 0;
   }

   ReleaseShellMenu();
   if (hwndOwner != NULL)
      DestroyWindow(hwndOwner);
   return id;
}

BOOL MenuTrackOther(IContextMenu *pMenu, LPCWSTR pszTitle, INT x, INT y, BOOL *pfEmpty)
{
   HWND hwndOwner = CreateOwner(NULL, pszTitle);
   HMENU hmenu = CreatePopupMenu();
   UINT uFlags = CMF_NORMAL | (GetKeyState(VK_SHIFT) < 0 ? CMF_EXTENDEDVERBS : 0);
   UINT id = 0;

   TakeMenu(pMenu);
   *pfEmpty = TRUE;
   if (hwndOwner != NULL && hmenu != NULL &&
      SUCCEEDED(IContextMenu_QueryContextMenu(s_pMenu, hmenu, 0, SHELLCMD_FIRST, SHELLCMD_LAST, uFlags)))
   {
      TidyLines(hmenu);
      *pfEmpty = GetMenuItemCount(hmenu) <= 0;
   }

   if (!*pfEmpty)
   {
      SetForegroundWindow(hwndOwner);
      id = (UINT)TrackPopupMenu(hmenu, TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD, x, y, 0, hwndOwner, NULL);
      if (id >= SHELLCMD_FIRST && id <= SHELLCMD_LAST)
         InvokeShellCommand(hwndOwner, id - SHELLCMD_FIRST, x, y);
   }

   ReleaseShellMenu();
   DestroyMenu(hmenu);
   if (hwndOwner != NULL)
      DestroyWindow(hwndOwner);
   return id != 0;
}
