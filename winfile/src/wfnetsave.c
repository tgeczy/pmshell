/********************************************************************

   wfnetsave.c

   Saving a file from the network: see wfnetsave.h.

   It comes in a thread, under a name with ".part" at its end, and gets its
   own name when all of it is there. So nothing that breaks off looks like
   the file, and an older file is replaced only by a whole one.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetsave.h"
#include "wfnetweb.h"
#include "wfnetftp.h"

#include <commctrl.h>
#include <commdlg.h>
#include <shlwapi.h>

#define UM_DONE         (WM_APP + 1)
#define ID_TIMER        1
#define TIMER_MS        500
#define PATH_CCH        1024

typedef struct {
   LONG cOwners;                          /* the thread and the dialog; the last one frees it */
   volatile LONG bStopped;
   HWND hwnd;
   HANDLE hFile;
   DWORD dwError;
   ULONGLONG cbDone, cbAll;               /* cbAll is 0 if the server does not tell */
   WCHAR szUrl[NETPATH_CCH];
   WCHAR szName[NETTITLE_CCH];
   WCHAR szPath[PATH_CCH];
   WCHAR szPart[PATH_CCH + 8];
} SAVE;

typedef BOOL (WINAPI *SAVENAMEPROC)(LPOPENFILENAMEW);
typedef VOID (*ANYPROC)(VOID);

static VOID
Release(SAVE *pSave)
{
   if (InterlockedDecrement(&pSave->cOwners) == 0)
      LocalFree(pSave);
}

/* ---- The thread ---- */

static DWORD WINAPI
Sink(VOID *pv, const BYTE *pb, DWORD cb, ULONGLONG cbAll)
{
   SAVE *pSave = pv;
   DWORD cbWritten;

   if (pSave->bStopped)
      return ERROR_CANCELLED;
   if (!WriteFile(pSave->hFile, pb, cb, &cbWritten, NULL))
      return GetLastError();
   if (cbWritten != cb)
      return ERROR_DISK_FULL;
   pSave->cbAll = cbAll;
   pSave->cbDone += cb;
   return NO_ERROR;
}

/* Windows asks before it starts a program that came from elsewhere. Only NTFS can keep this. */
static VOID
MarkAsFromElsewhere(LPCWSTR pszPath)
{
   static const CHAR szMark[] = "[ZoneTransfer]\r\nZoneId=3\r\n";
   WCHAR szStream[PATH_CCH + 32];
   HANDLE hFile;
   DWORD cb;

   wnsprintfW(szStream, COUNTOF(szStream), L"%s:Zone.Identifier", pszPath);
   hFile = CreateFileW(szStream, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
   if (hFile != INVALID_HANDLE_VALUE) {
      WriteFile(hFile, szMark, sizeof(szMark) - 1, &cb, NULL);
      CloseHandle(hFile);
   }
}

static DWORD WINAPI
SaveThread(LPVOID pv)
{
   SAVE *pSave = pv;
   NETWAITER waiter;

   waiter.hwnd = pSave->hwnd;
   waiter.pnNow = &pSave->bStopped;
   waiter.nJob = FALSE;
   pSave->dwError = NetWebGet(&waiter, pSave->szUrl, Sink, pSave);
   if (!pSave->dwError && pSave->cbAll && pSave->cbDone != pSave->cbAll)
      pSave->dwError = ERROR_HANDLE_EOF;
   CloseHandle(pSave->hFile);

   if (!pSave->dwError && !pSave->bStopped) {
      MarkAsFromElsewhere(pSave->szPart);
      if (!MoveFileExW(pSave->szPart, pSave->szPath, MOVEFILE_REPLACE_EXISTING))
         pSave->dwError = GetLastError();
   }
   if (pSave->dwError || pSave->bStopped)
      DeleteFileW(pSave->szPart);
   if (!pSave->bStopped)
      PostMessage(pSave->hwnd, UM_DONE, 0, 0);
   Release(pSave);
   return 0;
}

/* ---- The dialog ---- */

static VOID
ShowHowFar(HWND hwnd, const SAVE *pSave)
{
   WCHAR szDone[40], szAll[40], szFormat[128], sz[256];

   StrFormatByteSizeW((LONGLONG)pSave->cbDone, szDone, COUNTOF(szDone));
   StrFormatByteSizeW((LONGLONG)pSave->cbAll, szAll, COUNTOF(szAll));
   LoadString(hAppInstance, pSave->cbAll ? IDS_NET_SAVEDOF : IDS_NET_SAVED, szFormat, COUNTOF(szFormat));
   wnsprintfW(sz, COUNTOF(sz), szFormat, szDone, szAll);
   SetDlgItemText(hwnd, IDC_NET_STATUS, sz);
   if (pSave->cbAll)
      SendDlgItemMessage(hwnd, IDC_NET_PROGRESS, PBM_SETPOS, (WPARAM)(pSave->cbDone * 100 / pSave->cbAll), 0);
}

static BOOL
Begin(HWND hwnd, SAVE *pSave)
{
   HANDLE hThread;

   pSave->hwnd = hwnd;
   pSave->cOwners = 2;
   hThread = CreateThread(NULL, 0, SaveThread, pSave, 0, NULL);
   if (!hThread) {
      pSave->dwError = GetLastError();
      pSave->cOwners = 1;
      CloseHandle(pSave->hFile);
      DeleteFileW(pSave->szPart);
      return FALSE;
   }
   CloseHandle(hThread);
   return TRUE;
}

static INT_PTR CALLBACK
SaveDlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
   SAVE *pSave = (SAVE *)GetWindowLongPtr(hwnd, DWLP_USER);
   WCHAR szFormat[128], sz[NETTITLE_CCH + 128];

   switch (uMsg) {
   case WM_INITDIALOG:
      pSave = (SAVE *)lParam;
      SetWindowLongPtr(hwnd, DWLP_USER, lParam);
      LoadString(hAppInstance, IDS_NET_SAVING, szFormat, COUNTOF(szFormat));
      wnsprintfW(sz, COUNTOF(sz), szFormat, pSave->szName);
      SetWindowText(hwnd, sz);
      if (!Begin(hwnd, pSave))
         EndDialog(hwnd, 0);
      ShowHowFar(hwnd, pSave);
      SetTimer(hwnd, ID_TIMER, TIMER_MS, NULL);
      return TRUE;

   case WM_TIMER:
      ShowHowFar(hwnd, pSave);
      return TRUE;

   case UM_DONE:
      EndDialog(hwnd, 0);
      return TRUE;

   case WM_COMMAND:
      if (LOWORD(wParam) != IDCANCEL)
         break;
      /* The thread may be waiting for the server. The file goes when it lets go of it, or when the program ends. */
      InterlockedExchange(&pSave->bStopped, TRUE);
      DeleteFileW(pSave->szPart);
      EndDialog(hwnd, ERROR_CANCELLED);
      return TRUE;
   }
   return FALSE;
}

/* ---- Where to ---- */

static DWORD
AskWhere(HWND hwnd, SAVE *pSave)
{
   HMODULE hModule = LoadLibraryW(L"comdlg32.dll");
   SAVENAMEPROC pfnSaveName = hModule ? (SAVENAMEPROC)(ANYPROC)GetProcAddress(hModule, "GetSaveFileNameW") : NULL;
   WCHAR szFilter[64];
   OPENFILENAMEW ofn;
   LPWSTR psz;

   if (!pfnSaveName)
      return ERROR_MOD_NOT_FOUND;
   lstrcpynW(pSave->szPath, pSave->szName, MAX_PATH);
   for (psz = pSave->szPath; *psz; psz++)
      if (*psz < L' ' || StrChrW(L"\\/:*?\"<>|", *psz))
         *psz = L'_';

   ZeroMemory(szFilter, sizeof(szFilter));
   LoadString(hAppInstance, IDS_NET_ALLFILES, szFilter, COUNTOF(szFilter) - 8);
   lstrcpynW(szFilter + lstrlenW(szFilter) + 1, L"*.*", 4);
   ZeroMemory(&ofn, sizeof(ofn));
   ofn.lStructSize = sizeof(ofn);
   ofn.hwndOwner = hwnd;
   ofn.lpstrFilter = szFilter;
   ofn.lpstrFile = pSave->szPath;
   ofn.nMaxFile = COUNTOF(pSave->szPath);
   ofn.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
   return pfnSaveName(&ofn) ? NO_ERROR : ERROR_CANCELLED;
}

DWORD
NetSave(HWND hwnd, LPCWSTR pszUrl, LPCWSTR pszName)
{
   SAVE *pSave = LocalAlloc(LPTR, sizeof(*pSave));
   INITCOMMONCONTROLSEX icc;
   DWORD dwError;

   if (!pSave)
      return ERROR_NOT_ENOUGH_MEMORY;
   pSave->cOwners = 1;
   lstrcpynW(pSave->szUrl, pszUrl, COUNTOF(pSave->szUrl));
   lstrcpynW(pSave->szName, pszName, COUNTOF(pSave->szName));
   dwError = AskWhere(hwnd, pSave);
   if (!dwError) {
      wnsprintfW(pSave->szPart, COUNTOF(pSave->szPart), L"%s.part", pSave->szPath);
      pSave->hFile = CreateFileW(pSave->szPart, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, CREATE_ALWAYS,
         FILE_ATTRIBUTE_NORMAL, NULL);
      if (pSave->hFile == INVALID_HANDLE_VALUE)
         dwError = GetLastError();
   }
   if (!dwError) {
      icc.dwSize = sizeof(icc);
      icc.dwICC = ICC_PROGRESS_CLASS;
      InitCommonControlsEx(&icc);
      dwError = (DWORD)DialogBoxParam(hAppInstance, L"NETSAVEDLG", hwnd, SaveDlgProc, (LPARAM)pSave);
      if (!dwError)
         dwError = pSave->dwError;
   }
   Release(pSave);
   return dwError;
}
