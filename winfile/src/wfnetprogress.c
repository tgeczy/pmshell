/********************************************************************

   wfnetprogress.c

   Work in a thread, and how far it is: see wfnetprogress.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetprogress.h"
#include "../../src/percentbar.h"

#include <commctrl.h>
#include <shlwapi.h>

#define UM_DONE         (WM_APP + 1)
#define ID_TIMER        1
#define TIMER_MS        500
#define WAIT_MS         8000
#define HOLD_MS         100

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
   InterlockedExchange(&pWork->bOver, TRUE);
   if (!pWork->bStopped)
      PostMessage(pWork->hwndTell, pWork->uMsgTell, pWork->nTell, 0);
   Release(pWork);
   InterlockedDecrement(&s_cRunning);
   return 0;
}

INT
NetProgressPercent(const NETPROGRESS *pWork)
{
   ULONGLONG cbDone = pWork->cbDone, cbAll = pWork->cbAll;     /* the thread goes on */

   return cbAll ? (INT)min(cbDone * 100 / cbAll, 100) : PERCENT_UNKNOWN;
}

static VOID
ShowHowFar(HWND hwnd, const NETPROGRESS *pWork)
{
   WCHAR szDone[40], szAll[40], szFormat[128], sz[NETPROGRESS_CCH], szBefore[NETPROGRESS_CCH];
   ULONGLONG cbDone = pWork->cbDone, cbAll = pWork->cbAll;     /* the thread goes on */

   pWork->pfnTitle(pWork, sz, COUNTOF(sz));
   GetWindowText(hwnd, szBefore, COUNTOF(szBefore));
   if (lstrcmp(sz, szBefore))
      SetWindowText(hwnd, sz);

   StrFormatByteSizeW((LONGLONG)cbDone, szDone, COUNTOF(szDone));
   StrFormatByteSizeW((LONGLONG)cbAll, szAll, COUNTOF(szAll));
   LoadString(hAppInstance, cbAll ? IDS_NET_SAVEDOF : IDS_NET_SAVED, szFormat, COUNTOF(szFormat));
   wnsprintfW(sz, COUNTOF(sz), szFormat, szDone, szAll);
   SetDlgItemText(hwnd, IDC_NET_STATUS, sz);
   PercentBar_Set(GetDlgItem(hwnd, IDC_NET_PROGRESS), NetProgressPercent(pWork));
}

BOOL
NetProgressBegin(NETPROGRESS *pWork)
{
   HANDLE hThread;

   InterlockedIncrement(&pWork->cOwners);
   InterlockedIncrement(&s_cRunning);
   hThread = CreateThread(NULL, 0, WorkThread, pWork, 0, NULL);
   if (!hThread) {
      pWork->dwError = GetLastError();
      InterlockedExchange(&pWork->bOver, TRUE);
      InterlockedDecrement(&pWork->cOwners);
      InterlockedDecrement(&s_cRunning);
      return FALSE;
   }
   CloseHandle(hThread);
   return TRUE;
}

VOID
NetProgressStop(NETPROGRESS *pWork)
{
   InterlockedExchange(&pWork->bStopped, TRUE);
   if (pWork->pfnStopped)
      pWork->pfnStopped(pWork);
}

DWORD
NetProgressStep(NETPROGRESS *pWork, DWORD cb)
{
   InterlockedExchangeAdd(&pWork->cbMoved, (LONG)cb);
   while (pWork->bPaused && !pWork->bStopped) {
      InterlockedExchange(&pWork->bHeld, TRUE);
      Sleep(HOLD_MS);
   }
   return pWork->bStopped ? ERROR_CANCELLED : NO_ERROR;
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
      PercentBar_Begin(GetDlgItem(hwnd, IDC_NET_PROGRESS));
      ShowHowFar(hwnd, pWork);
      pWork->hwnd = pWork->hwndTell = hwnd;
      pWork->uMsgTell = UM_DONE;
      if (!NetProgressBegin(pWork))
         EndDialog(hwnd, 0);
      SetTimer(hwnd, ID_TIMER, TIMER_MS, NULL);
      return TRUE;

   case WM_TIMER:
      ShowHowFar(hwnd, pWork);
      return TRUE;

   case UM_DONE:
      if (pWork->bOver)
         EndDialog(hwnd, 0);
      return TRUE;

   case WM_COMMAND:
      if (LOWORD(wParam) != IDCANCEL)
         break;
      NetProgressStop(pWork);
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
