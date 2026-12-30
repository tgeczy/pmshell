/********************************************************************

   wfnetfile.c

   Asking for files on this PC: see wfnetfile.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetfile.h"

#include <commdlg.h>

typedef BOOL (WINAPI *ASKPROC)(LPOPENFILENAMEW);
typedef VOID (*ANYPROC)(VOID);

static DWORD
Ask(HWND hwnd, LPCSTR pszFunction, DWORD dwFlags, LPWSTR pszPath, DWORD cchPath)
{
   HMODULE hModule = LoadLibraryW(L"comdlg32.dll");
   ASKPROC pfnAsk = hModule ? (ASKPROC)(ANYPROC)GetProcAddress(hModule, pszFunction) : NULL;
   WCHAR szFilter[64];
   OPENFILENAMEW ofn;

   if (!pfnAsk)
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
   return pfnAsk(&ofn) ? NO_ERROR : ERROR_CANCELLED;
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
