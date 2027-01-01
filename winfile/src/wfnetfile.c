/********************************************************************

   wfnetfile.c

   Asking for files on this PC: see wfnetfile.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetfile.h"
#include "wfnetplace.h"

#include <commdlg.h>
#include <shlobj.h>
#include <shlwapi.h>

typedef BOOL (WINAPI *ASKPROC)(LPOPENFILENAMEW);
typedef DWORD (WINAPI *WHYPROC)(VOID);
typedef VOID (*ANYPROC)(VOID);

static DWORD
Ask(HWND hwnd, LPCSTR pszFunction, DWORD dwFlags, LPWSTR pszPath, DWORD cchPath)
{
   HMODULE hModule = LoadLibraryW(L"comdlg32.dll");
   ASKPROC pfnAsk = hModule ? (ASKPROC)(ANYPROC)GetProcAddress(hModule, pszFunction) : NULL;
   WHYPROC pfnWhy = hModule ? (WHYPROC)(ANYPROC)GetProcAddress(hModule, "CommDlgExtendedError") : NULL;
   WCHAR szFilter[64];
   OPENFILENAMEW ofn;
   DWORD dwError = NO_ERROR;

   if (!pfnAsk || !pfnWhy)
      return ERROR_MOD_NOT_FOUND;
   ZeroMemory(szFilter, sizeof(szFilter));
   LoadString(hAppInstance, IDS_NET_ALLFILES, szFilter, COUNTOF(szFilter) - 8);
   lstrcpynW(szFilter + lstrlenW(szFilter) + 1, L"*.*", 4);
   ZeroMemory(&ofn, sizeof(ofn));
   ofn.lStructSize = sizeof(ofn);
   ofn.hwndOwner = hwnd;
   ofn.lpstrFilter = szFilter;
   ofn.lpstrFile = pszPath;
   ofn.nMaxFile = cchPath;
   ofn.Flags = OFN_EXPLORER | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | dwFlags;
   if (!pfnAsk(&ofn))
      dwError = pfnWhy() ? ERROR_FILENAME_EXCED_RANGE : ERROR_CANCELLED;    /* more names than there is room for */
   FreeLibrary(hModule);
   return dwError;
}

DWORD
NetFileAskWhere(HWND hwnd, LPWSTR pszPath, DWORD cchPath)
{
   return Ask(hwnd, "GetSaveFileNameW", OFN_OVERWRITEPROMPT, pszPath, cchPath);
}

DWORD
NetFileAskWhich(HWND hwnd, LPWSTR pszPaths, DWORD cchPaths)
{
   pszPaths[0] = CHAR_NULL;
   return Ask(hwnd, "GetOpenFileNameW", OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT, pszPaths, cchPaths);
}

DWORD
NetFileAskFolder(HWND hwnd, LPCWSTR pszName, LPWSTR pszPath)
{
   WCHAR szFormat[128], szAsk[NETTITLE_CCH + 128];
   LPITEMIDLIST pidl;
   BROWSEINFOW bi;
   BOOL bDone;

   LoadString(hAppInstance, IDS_NET_WHERETO, szFormat, COUNTOF(szFormat));
   wnsprintfW(szAsk, COUNTOF(szAsk), szFormat, pszName);
   ZeroMemory(&bi, sizeof(bi));
   bi.hwndOwner = hwnd;
   bi.lpszTitle = szAsk;
   bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
   pidl = SHBrowseForFolderW(&bi);
   if (!pidl)
      return ERROR_CANCELLED;
   bDone = SHGetPathFromIDListW(pidl, pszPath);
   CoTaskMemFree(pidl);
   return bDone ? NO_ERROR : ERROR_PATH_NOT_FOUND;
}
