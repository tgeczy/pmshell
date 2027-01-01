/********************************************************************

   wfnetview.c

   Copies of files of a server, to be looked at: see wfnetview.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetview.h"
#include "../../src/apps/frontpass.h"

#include <shellapi.h>
#include <shlwapi.h>

#define VIEW_FOLDER     L"PMShell-View"
#define KEEP_DAYS       3
#define NAME_CCH        8

/* Only what has the form that we give it: eight hexadecimal digits. */
static BOOL
IsOurs(const WIN32_FIND_DATAW *pfd)
{
   return (pfd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
      !(pfd->dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && lstrlenW(pfd->cFileName) == NAME_CCH &&
      StrSpnW(pfd->cFileName, L"0123456789abcdef") == NAME_CCH;
}

static BOOL
IsOld(const FILETIME *pft)
{
   FILETIME ftNow;
   ULARGE_INTEGER uliNow, uliThen;

   GetSystemTimeAsFileTime(&ftNow);
   uliNow.LowPart = ftNow.dwLowDateTime;
   uliNow.HighPart = ftNow.dwHighDateTime;
   uliThen.LowPart = pft->dwLowDateTime;
   uliThen.HighPart = pft->dwHighDateTime;
   return uliNow.QuadPart > uliThen.QuadPart + (ULONGLONG)KEEP_DAYS * 24 * 3600 * 10000000;
}

/* The one file in it, and the folder. What a program still has open stays. */
static VOID
Remove(LPCWSTR pszFolder)
{
   WCHAR sz[2 * MAX_PATH];
   WIN32_FIND_DATAW fd;
   HANDLE hFind;

   wnsprintfW(sz, COUNTOF(sz), L"%s\\*", pszFolder);
   hFind = FindFirstFileW(sz, &fd);
   if (hFind != INVALID_HANDLE_VALUE) {
      do {
         wnsprintfW(sz, COUNTOF(sz), L"%s\\%s", pszFolder, fd.cFileName);
         if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            DeleteFileW(sz);
      } while (FindNextFileW(hFind, &fd));
      FindClose(hFind);
   }
   RemoveDirectoryW(pszFolder);
}

static VOID
RemoveOld(LPCWSTR pszAll)
{
   WCHAR sz[2 * MAX_PATH];
   WIN32_FIND_DATAW fd;
   HANDLE hFind;

   wnsprintfW(sz, COUNTOF(sz), L"%s\\*", pszAll);
   hFind = FindFirstFileW(sz, &fd);
   if (hFind == INVALID_HANDLE_VALUE)
      return;
   do {
      wnsprintfW(sz, COUNTOF(sz), L"%s\\%s", pszAll, fd.cFileName);
      if (IsOurs(&fd) && IsOld(&fd.ftCreationTime))
         Remove(sz);
   } while (FindNextFileW(hFind, &fd));
   FindClose(hFind);
}

DWORD
NetViewFolder(LPWSTR pszFolder)
{
   WCHAR szAll[MAX_PATH];
   DWORD dw = GetTickCount();
   INT i;

   if (!GetTempPathW(COUNTOF(szAll), szAll) || !PathAppendW(szAll, VIEW_FOLDER) || lstrlenW(szAll) + NAME_CCH + 2 > MAX_PATH)
      return ERROR_FILENAME_EXCED_RANGE;
   if (!CreateDirectoryW(szAll, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
      return GetLastError();
   RemoveOld(szAll);
   for (i = 0; i < 100; i++) {
      wnsprintfW(pszFolder, MAX_PATH, L"%s\\%08lx", szAll, dw + i);
      if (CreateDirectoryW(pszFolder, NULL))
         return NO_ERROR;
      if (GetLastError() != ERROR_ALREADY_EXISTS)
         break;
   }
   return GetLastError();
}

VOID
NetViewOpen(HWND hwnd, LPCWSTR pszPath, NETVIEW nHow)
{
   SHELLEXECUTEINFOW sei;

   ZeroMemory(&sei, sizeof(sei));
   sei.cbSize = sizeof(sei);
   sei.hwnd = hwnd;
   sei.lpFile = pszPath;
   sei.nShow = SW_SHOWNORMAL;
   if (nHow == VIEW_ASKWITH) {
      sei.fMask = SEE_MASK_INVOKEIDLIST;
      sei.lpVerb = L"openas";
   }
   FrontPass_Give();
   ShellExecuteExW(&sei);
}
