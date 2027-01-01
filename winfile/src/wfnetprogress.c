/********************************************************************

   wfnetprogress.c

   Work in a thread, and how far it is: see wfnetprogress.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetprogress.h"

#include <commctrl.h>
#include <shlwapi.h>

#define UM_DONE         (WM_APP + 1)
#define ID_TIMER        1
#define TIMER_MS        500
#define WAIT_MS         8000

static LONG s_cRunning;

static VOID
Release(NETPROGRESS *pWork)
{
   if (InterlockedDecrement(&pWork->cOwners) >= 0)    /* the caller is not counted */
      return;
   if (pWork->pfnFree)
      pWork->pfnFree(pWork);
   LocalFree(pWork);
}

static DWORD WINAPI
WorkThread(LPVOID pv)
{
   NETPROGRESS *pWork = pv;

   pWork->dwError = pWork->pfnWork(pWork);
   if (!pWork->bStopped)
      PostMessage(pWork->hwnd, UM_DONE, 0, 0);
   Release(pWork);
   InterlockedDecrement(&s_cRunning);
   return 0;
}

static VOID
ShowHowFar(HWND hwnd, const NETPROGRESS *pWork)
{
   WCHAR szDone[40], szAll[40], szFormat[128], sz[NETPROGRESS_CCH], szBefore[NETPROGRESS_CCH];

   pWork->pfnTitle(pWork, sz, COUNTOF(sz));
   GetWindowText(hwnd, szBefore, COUNTOF(szBefore));
   if (lstrcmp(sz, szBefore))
      SetWindowText(hwnd, sz);

   StrFormatByteSizeW((LONGLONG)pWork->cbDone, szDone, COUNTOF(szDone));
   StrFormatByteSizeW((LONGLONG)pWork->cbAll, szAll, COUNTOF(szAll));
   LoadString(hAppInstance, pWork->cbAll ? IDS_NET_SAVEDOF : IDS_NET_SAVED, szFormat, COUNTOF(szFormat));
   wnsprintfW(sz, COUNTOF(sz), szFormat, szDone, szAll);
   SetDlgItemText(hwnd, IDC_NET_STATUS, sz);
   if (pWork->cbAll)
      SendDlgItemMessage(hwnd, IDC_NET_PROGRESS, PBM_SETPOS, (WPARAM)(pWork->cbDone * 100 / pWork->cbAll), 0);
}

static BOOL
Begin(HWND hwnd, NETPROGRESS *pWork)
{
   HANDLE hThread;

   pWork->hwnd = hwnd;
   InterlockedIncrement(&pWork->cOwners);
   InterlockedIncrement(&s_cRunning);
   hThread = CreateThread(NULL, 0, WorkThread, pWork, 0, NULL);
   if (!hThread) {
      pWork->dwError = GetLastError();
      InterlockedDecrement(&pWork->cOwners);
      InterlockedDecrement(&s_cRunning);
      return FALSE;
   }
   CloseHandle(hThread);
   return TRUE;
}

static INT_PTR CALLBACK
WorkDlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
   NETPROGRESS *pWork = (NETPROGRESS *)GetWindowLongPtr(hwnd, DWLP_USER);

   switch (uMsg) {
   case WM_INITDIALOG:
      if (pWork)
         return TRUE;            /* not from Windows */
      pWork = (NETPROGRESS *)lParam;
      SetWindowLongPtr(hwnd, DWLP_USER, lParam);
      ShowHowFar(hwnd, pWork);
      if (!Begin(hwnd, pWork))
         EndDialog(hwnd, 0);
      SetTimer(hwnd, ID_TIMER, TIMER_MS, NULL);
      return TRUE;

   case WM_TIMER:
      ShowHowFar(hwnd, pWork);
      return TRUE;

   case UM_DONE:
      EndDialog(hwnd, 0);
      return TRUE;

   case WM_COMMAND:
      if (LOWORD(wParam) != IDCANCEL)
         break;
      InterlockedExchange(&pWork->bStopped, TRUE);
      if (pWork->pfnStopped)
         pWork->pfnStopped(pWork);
      EndDialog(hwnd, ERROR_CANCELLED);
      return TRUE;
   }
   return FALSE;
}

DWORD
NetProgressRun(HWND hwnd, NETPROGRESS *pWork)
{
   INITCOMMONCONTROLSEX icc;
   DWORD dwError;

   icc.dwSize = sizeof(icc);
   icc.dwICC = ICC_PROGRESS_CLASS;
   InitCommonControlsEx(&icc);
   dwError = (DWORD)DialogBoxParam(hAppInstance, L"NETSAVEDLG", hwnd, WorkDlgProc, (LPARAM)pWork);
   return dwError ? dwError : pWork->dwError;
}

VOID
NetProgressWait(VOID)
{
   DWORD dwStart = GetTickCount();

   while (InterlockedExchangeAdd(&s_cRunning, 0) > 0 && GetTickCount() - dwStart < WAIT_MS)
      Sleep(50);
}

VOID
NetProgressFree(NETPROGRESS *pWork)
{
   Release(pWork);
}
