/********************************************************************

   wfopenwith.c

   The programs for a kind of file: see wfopenwith.h.

   Since Windows Vista there is a list to ask for, with the apps of the
   Microsoft Store in it. Before that the names are gathered from where
   programs and Windows note them down. Explorer's own submenu could be
   had there too, but its entries are only drawn and have no text.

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

#define CMD_CHOOSE      0x4F00      /* above File Manager's own commands, below those of Windows in wfmenu.c */
#define CMD_PROGRAM     0x4F01
#define PROGRAMS_MAX    32
#define EXE_CCH         80
#define NAME_CCH        128

/* The part of Windows that puts "Open With" into its menus. */
static const CLSID s_clsidOpenWith =
   { 0x09799AFB, 0xAD67, 0x11D1, { 0xAB, 0xCD, 0x00, 0xC0, 0x4F, 0xC3, 0x09, 0x36 } };

typedef HRESULT (WINAPI *ENUMHANDLERS)(PCWSTR, ASSOC_FILTER, IEnumAssocHandlers **);

typedef struct {
   IAssocHandler *pHandler;         /* since Windows Vista */
   HBITMAP hbmp;
   WCHAR szExe[EXE_CCH];            /* before it: "notepad.exe" */
} PROGRAM;

/* They stay until the submenu opens again: the command comes when the menu is gone. */
static PROGRAM s_aPrograms[PROGRAMS_MAX];
static INT s_cPrograms;
static IDataObject *s_pFiles;

/* ---- The submenu ---- */

static BOOL IsOpenWith(HMENU hmenu)
{
   INT cItems = GetMenuItemCount(hmenu);

   return cItems > 0 && GetMenuItemID(hmenu, cItems - 1) == CMD_CHOOSE;
}

static VOID AppendChoose(HMENU hmenu)
{
   WCHAR szText[NAME_CCH];

   LoadString(hAppInstance, IDS_CHOOSEAPP, szText, COUNTOF(szText));
   AppendMenu(hmenu, MF_STRING, CMD_CHOOSE, szText);
}

/* In a menu an ampersand marks the next letter; two of them are one. */
static VOID AppendProgram(HMENU hmenu, LPCWSTR pszName)
{
   PROGRAM *pProgram = &s_aPrograms[s_cPrograms];
   WCHAR szText[2 * NAME_CCH];
   MENUITEMINFO mii;
   INT cch = 0;

   for (; *pszName && cch < (INT)COUNTOF(szText) - 2; pszName++) {
      if (*pszName == L'&')
         szText[cch++] = L'&';
      szText[cch++] = *pszName;
   }
   szText[cch] = CHAR_NULL;

   AppendMenu(hmenu, MF_STRING, CMD_PROGRAM + s_cPrograms, szText);
   if (pProgram->hbmp) {
      ZeroMemory(&mii, sizeof(mii));
      mii.cbSize = sizeof(mii);
      mii.fMask = MIIM_BITMAP;
      mii.hbmpItem = pProgram->hbmp;
      SetMenuItemInfo(hmenu, CMD_PROGRAM + s_cPrograms, FALSE, &mii);
   }
   s_cPrograms++;
}

static VOID Forget(VOID)
{
   while (s_cPrograms > 0) {
      PROGRAM *pProgram = &s_aPrograms[--s_cPrograms];

      if (pProgram->pHandler)
         IAssocHandler_Release(pProgram->pHandler);
      if (pProgram->hbmp)
         DeleteObject(pProgram->hbmp);
      ZeroMemory(pProgram, sizeof(*pProgram));
   }

   if (s_pFiles)
      IDataObject_Release(s_pFiles);
   s_pFiles = NULL;
}

/* ---- Since Windows Vista ---- */

/* An icon from before Windows XP has no transparency of its own, only a mask, and would not be seen at all. */
static VOID TakeMask(DWORD *pdwBits, HDC hdc, HICON hIcon, INT cx)
{
   INT i, cPixels = cx * cx;
   DWORD *pdwColors;

   for (i = 0; i < cPixels; i++) {
      if (pdwBits[i] >> 24)
         return;
   }
   /* The mask over a copy of the colors: where it is black, the icon is. */
   pdwColors = (DWORD *)LocalAlloc(LPTR, cPixels * sizeof(DWORD));
   if (!pdwColors)
      return;
   CopyMemory(pdwColors, pdwBits, cPixels * sizeof(DWORD));
   DrawIconEx(hdc, 0, 0, hIcon, cx, cx, 0, NULL, DI_MASK);
   GdiFlush();
   for (i = 0; i < cPixels; i++)
      pdwBits[i] = (pdwBits[i] & 0xFFFFFF) ? 0 : 0xFF000000 | pdwColors[i];
   LocalFree(pdwColors);
}

static HBITMAP PictureOf(HICON hIcon)
{
   INT cx = GetSystemMetrics(SM_CXSMICON);
   BITMAPINFO bmi;
   DWORD *pdwBits = NULL;
   HDC hdc = CreateCompatibleDC(NULL);
   HBITMAP hbmp;
   HGDIOBJ hbmpOld;

   ZeroMemory(&bmi, sizeof(bmi));
   bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
   bmi.bmiHeader.biWidth = cx;
   bmi.bmiHeader.biHeight = -cx;
   bmi.bmiHeader.biPlanes = 1;
   bmi.bmiHeader.biBitCount = 32;
   hbmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, (void **)&pdwBits, NULL, 0);
   if (hbmp) {
      hbmpOld = SelectObject(hdc, hbmp);
      DrawIconEx(hdc, 0, 0, hIcon, cx, cx, 0, NULL, DI_NORMAL);
      GdiFlush();
      TakeMask(pdwBits, hdc, hIcon, cx);
      SelectObject(hdc, hbmpOld);
   }
   DeleteDC(hdc);
   return hbmp;
}

/* An app of the Microsoft Store has a name in place of the file, and no icon is shown for it. */
static HBITMAP PictureOfHandler(IAssocHandler *pHandler)
{
   LPWSTR pszFile = NULL;
   HBITMAP hbmp = NULL;
   HICON hIcon = NULL;
   INT iIcon = 0;

   if (SUCCEEDED(IAssocHandler_GetIconLocation(pHandler, &pszFile, &iIcon)) && pszFile && pszFile[0] != L'@' &&
      ExtractIconEx(pszFile, iIcon, NULL, &hIcon, 1) && hIcon) {
      hbmp = PictureOf(hIcon);
      DestroyIcon(hIcon);
   }
   CoTaskMemFree(pszFile);
   return hbmp;
}

/* Windows gives no name for a program that is not there any more. */
static VOID AppendHandlers(HMENU hmenu, ENUMHANDLERS pfnEnum, LPCWSTR pszExt)
{
   IEnumAssocHandlers *pEnum = NULL;
   IAssocHandler *pHandler;

   if (FAILED(pfnEnum(pszExt, ASSOC_FILTER_RECOMMENDED, &pEnum)))
      return;

   while (s_cPrograms < PROGRAMS_MAX && IEnumAssocHandlers_Next(pEnum, 1, &pHandler, NULL) == S_OK) {
      LPWSTR pszName = NULL;

      if (SUCCEEDED(IAssocHandler_GetUIName(pHandler, &pszName)) && pszName && pszName[0]) {
         s_aPrograms[s_cPrograms].pHandler = pHandler;
         s_aPrograms[s_cPrograms].hbmp = PictureOfHandler(pHandler);
         AppendProgram(hmenu, pszName);
      } else {
         IAssocHandler_Release(pHandler);
      }
      CoTaskMemFree(pszName);
   }
   IEnumAssocHandlers_Release(pEnum);
}

/* ---- Before Windows Vista ---- */

static VOID AppendExe(HMENU hmenu, LPCWSTR pszExe)
{
   WCHAR szPath[MAX_PATH], szName[NAME_CCH];
   DWORD cch = COUNTOF(szPath);
   INT i;

   /* It shows pictures with a part of Windows, and has no window of its own. */
   if (s_cPrograms == PROGRAMS_MAX || lstrlen(pszExe) >= EXE_CCH || !lstrcmpi(pszExe, L"rundll32.exe"))
      return;
   for (i = 0; i < s_cPrograms; i++) {
      if (!lstrcmpi(s_aPrograms[i].szExe, pszExe))
         return;
   }

   if (FAILED(AssocQueryString(ASSOCF_INIT_BYEXENAME | ASSOCF_VERIFY, ASSOCSTR_EXECUTABLE, pszExe, NULL, szPath, &cch)))
      return;

   cch = COUNTOF(szName);
   if (FAILED(AssocQueryString(ASSOCF_INIT_BYEXENAME, ASSOCSTR_FRIENDLYAPPNAME, pszExe, NULL, szName, &cch)))
      lstrcpyn(szName, pszExe, COUNTOF(szName));

   lstrcpyn(s_aPrograms[s_cPrograms].szExe, pszExe, EXE_CCH);
   AppendProgram(hmenu, szName);
}

/* Programs are noted down as keys with the name of the program. */
static VOID AppendKeys(HMENU hmenu, LPCWSTR pszFormat, LPCWSTR pszWhat)
{
   WCHAR szKey[MAX_PATH], szExe[MAX_PATH];
   DWORD i, cch;
   HKEY hkey;

   wnsprintf(szKey, COUNTOF(szKey), pszFormat, pszWhat);
   if (RegOpenKeyEx(HKEY_CLASSES_ROOT, szKey, 0, KEY_READ, &hkey) != ERROR_SUCCESS)
      return;

   for (i = 0; cch = COUNTOF(szExe), RegEnumKeyEx(hkey, i, szExe, &cch, NULL, NULL, NULL, NULL) == ERROR_SUCCESS; i++)
      AppendExe(hmenu, szExe);
   RegCloseKey(hkey);
}

/* FALSE if it is anything but text. Only text has an end for certain. */
static BOOL ReadText(HKEY hkey, LPCWSTR pszKey, LPCWSTR pszValue, LPWSTR pszOut, DWORD cchOut)
{
   DWORD dwType, cb = (cchOut - 1) * sizeof(WCHAR);

   ZeroMemory(pszOut, cchOut * sizeof(WCHAR));
   return SHGetValue(hkey, pszKey, pszValue, &dwType, pszOut, &cb) == ERROR_SUCCESS && dwType == REG_SZ;
}

/* What the user chose before: one letter for each, and MRUList has the letters, the last one first. */
static VOID AppendChosen(HMENU hmenu, LPCWSTR pszExt)
{
   WCHAR szKey[MAX_PATH], szOrder[PROGRAMS_MAX], szExe[MAX_PATH], szValue[2] = L"";
   INT i;

   wnsprintf(szKey, COUNTOF(szKey),
      L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\%s\\OpenWithList", pszExt);
   if (!ReadText(HKEY_CURRENT_USER, szKey, L"MRUList", szOrder, COUNTOF(szOrder)))
      return;

   for (i = 0; szOrder[i]; i++) {
      szValue[0] = szOrder[i];
      if (ReadText(HKEY_CURRENT_USER, szKey, szValue, szExe, COUNTOF(szExe)))
         AppendExe(hmenu, szExe);
   }
}

static VOID AppendNoted(HMENU hmenu, LPCWSTR pszExt)
{
   WCHAR szText[MAX_PATH];
   DWORD cch = COUNTOF(szText);

   if (SUCCEEDED(AssocQueryString(ASSOCF_VERIFY, ASSOCSTR_EXECUTABLE, pszExt, NULL, szText, &cch)))
      AppendExe(hmenu, PathFindFileName(szText));
   AppendChosen(hmenu, pszExt);
   AppendKeys(hmenu, L"%s\\OpenWithList", pszExt);

   /* "text" or "image", since Windows XP. */
   if (ReadText(HKEY_CLASSES_ROOT, pszExt, L"PerceivedType", szText, COUNTOF(szText)))
      AppendKeys(hmenu, L"SystemFileAssociations\\%s\\OpenWithList", szText);
}

/* As if the files were of the kind that belongs to the program: Windows takes its command from there. */
static BOOL OpenByExe(LPCWSTR pszExe, HWND hwnd)
{
   LPWSTR pszFiles = GetSelection(4, NULL);
   LPWSTR psz = pszFiles;
   WCHAR szFile[MAXPATHLEN];
   SHELLEXECUTEINFO sei;
   HKEY hkey = NULL;

   if (FAILED(AssocQueryKey(ASSOCF_INIT_BYEXENAME, ASSOCKEY_SHELLEXECCLASS, pszExe, NULL, &hkey)))
      hkey = NULL;

   while (hkey && psz && (psz = GetNextFile(psz, szFile, COUNTOF(szFile))) != NULL) {
      ZeroMemory(&sei, sizeof(sei));
      sei.cbSize = sizeof(sei);
      sei.fMask = SEE_MASK_CLASSKEY;
      sei.hwnd = hwnd;
      sei.lpFile = szFile;
      sei.hkeyClass = hkey;
      sei.nShow = SW_SHOWNORMAL;
      ShellExecuteEx(&sei);
   }

   LocalFree(pszFiles);
   if (hkey)
      RegCloseKey(hkey);
   return hkey != NULL;
}

/* ---- For the rest of File Manager ---- */

VOID OpenWithInsert(HMENU hmenu, LPCWSTR pszText)
{
   HMENU hmenuPrograms = CreatePopupMenu();
   MENUITEMINFO mii;

   AppendChoose(hmenuPrograms);

   ZeroMemory(&mii, sizeof(mii));
   mii.cbSize = sizeof(mii);
   mii.fMask = MIIM_ID | MIIM_SUBMENU | MIIM_TYPE;
   mii.fType = MFT_STRING;
   mii.wID = IDM_OPENWITH;
   mii.hSubMenu = hmenuPrograms;
   mii.dwTypeData = (LPWSTR)pszText;
   if (!InsertMenuItem(hmenu, IDM_MOVE, FALSE, &mii))
      DestroyMenu(hmenuPrograms);
}

BOOL OpenWithFill(HMENU hmenu, HWND hwnd)
{
   ENUMHANDLERS pfnEnum = (ENUMHANDLERS)(void *)GetProcAddress(GetModuleHandle(L"shell32.dll"), "SHAssocEnumHandlers");
   WCHAR szFile[MAXPATHLEN];
   LPWSTR pszFiles, pszExt;

   if (!IsOpenWith(hmenu))
      return FALSE;

   while (DeleteMenu(hmenu, 0, MF_BYPOSITION))
      ;
   Forget();

   pszFiles = GetSelection(1 | 4, NULL);
   if (pszFiles && GetNextFile(pszFiles, szFile, COUNTOF(szFile))) {
      pszExt = PathFindExtension(szFile);
      if (pszExt[0] && !pfnEnum)
         AppendNoted(hmenu, pszExt);
      else if (pszExt[0] && (s_pFiles = MenuGetShellObject(hwnd, &IID_IDataObject)) != NULL)
         AppendHandlers(hmenu, pfnEnum, pszExt);
   }
   LocalFree(pszFiles);

   if (s_cPrograms > 0)
      AppendMenu(hmenu, MF_SEPARATOR, 0, NULL);
   AppendChoose(hmenu);
   return TRUE;
}

BOOL OpenWithIsNamed(LPCWSTR pszText, HWND hwnd)
{
   static WCHAR szName[NAME_CCH];      /* asked for once */
   IDataObject *pFiles;
   IShellExtInit *pInit = NULL;
   IContextMenu *pMenu = NULL;
   HMENU hmenu;

   if (!szName[0] && (pFiles = MenuGetShellObject(hwnd, &IID_IDataObject)) != NULL) {
      hmenu = CreatePopupMenu();
      if (SUCCEEDED(CoCreateInstance(&s_clsidOpenWith, NULL, CLSCTX_INPROC_SERVER, &IID_IShellExtInit, (void **)&pInit)) &&
         SUCCEEDED(IShellExtInit_Initialize(pInit, NULL, pFiles, NULL)) &&
         SUCCEEDED(IShellExtInit_QueryInterface(pInit, &IID_IContextMenu, (void **)&pMenu)) &&
         SUCCEEDED(IContextMenu_QueryContextMenu(pMenu, hmenu, 0, 1, SHRT_MAX, CMF_NORMAL)))
         GetMenuString(hmenu, 0, szName, COUNTOF(szName), MF_BYPOSITION);
      if (pMenu)
         IContextMenu_Release(pMenu);
      if (pInit)
         IShellExtInit_Release(pInit);
      DestroyMenu(hmenu);
      IDataObject_Release(pFiles);
   }

   return szName[0] && lstrcmp(szName, pszText) == 0;
}

BOOL OpenWithRun(UINT id, HWND hwnd)
{
   PROGRAM *pProgram = &s_aPrograms[0];
   BOOL bOpened = FALSE;

   if (id < CMD_CHOOSE || id >= CMD_PROGRAM + PROGRAMS_MAX)
      return FALSE;

   TypeAheadString(CHAR_NULL, NULL);
   if (id >= CMD_PROGRAM && id < (UINT)(CMD_PROGRAM + s_cPrograms)) {
      pProgram += id - CMD_PROGRAM;
      FrontPass_Give();
      bOpened = pProgram->pHandler ? SUCCEEDED(IAssocHandler_Invoke(pProgram->pHandler, s_pFiles)) :
         OpenByExe(pProgram->szExe, hwnd);
   }

   /* Also if a program could not be started: then the user takes another one. */
   if (!bOpened)
      MenuOpenWith(hwnd);
   return TRUE;
}
