/********************************************************************

   wfnetjobs.c

   The Transfers window: see wfnetjobs.h.

   A line of the list changes only when something happens to the transfer:
   a screen reader reads a line again with every change. The numbers are in a
   field of their own, which holds still while the keyboard is in it.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetjobs.h"
#include "wfneticon.h"
#include "wfnetspeed.h"
#include "wfnetwork.h"
#include "wfa11y.h"
#include "../../src/percentbar.h"

#include <commctrl.h>
#include <shlwapi.h>

#define UM_JOBOVER      (WM_APP + 1)
#define UM_ICON         (WM_APP + 2)
#define ID_TIMER        1
#define TIMER_MS        1000
#define TIP_MS          10000                /* so often the words of the icon change at most */
#define LINGER_MS       300000               /* the icon of one that nobody has seen the end of */
#define TEXT_CCH        1024

static HWND s_hwnd, s_hwndList;
static const NETJOBSOWNER *s_pOwner;
static INT s_cUnseen;                        /* are over, and the user has been elsewhere */
static WCHAR s_szUnseen[128];                /* how the last of them has ended, */
static WPARAM s_idUnseen;                    /* and which it was */
static DWORD s_dwTip, s_dwOver;
static LONG s_cAgain;
static WPARAM s_idSpeed;                     /* whose speed it is */

/* ---- Words ---- */

static LPWSTR
Say(LPWSTR psz, INT cch, UINT ids, LPCWSTR pszName)
{
   WCHAR szFormat[256];

   if (!LoadString(hAppInstance, ids, szFormat, COUNTOF(szFormat)))
      szFormat[0] = CHAR_NULL;
   wnsprintfW(psz, cch, szFormat, pszName);
   return psz;
}

static VOID
SayState(const NETJOB *pJob, LPWSTR psz, INT cch)
{
   switch (pJob->nState) {
   case JOB_WAITING:
      Say(psz, cch, IDS_JOB_WAITING, NULL);
      break;
   case JOB_RUNNING:
      Say(psz, cch, NetQueuePaused() ? IDS_JOB_PAUSED : pJob->bUpload ? IDS_JOB_UPLOADING : IDS_JOB_SAVING,
         pJob->szWhere);
      break;
   case JOB_DONE:
      Say(psz, cch, IDS_JOB_COMPLETED, NULL);
      break;
   case JOB_FAILED:
      Say(psz, cch, IDS_JOB_FAILED, NULL);
      break;
   case JOB_STOPPED:
      Say(psz, cch, IDS_JOB_STOPPED, NULL);
      break;
   }
}

/* "two.txt cannot be uploaded." and why. */
static VOID
SayEnd(const NETJOB *pJob, LPWSTR psz, INT cch)
{
   if (pJob->nState != JOB_STOPPED && pJob->dwError)
      NetworkErrorText(pJob->bUpload ? IDS_NET_CANNOTSEND : IDS_NET_CANNOTSAVE, pJob->dwError, pJob->szEnd, L" ",
         psz, cch);
   else
      Say(psz, cch, pJob->nState == JOB_DONE ? IDS_JOB_HASCOMPLETED : IDS_JOB_WASSTOPPED, NULL);
}

static VOID
SayMore(const NETJOB *pJob, LPWSTR psz, INT cch)
{
   WCHAR sz[NETPROGRESS_CCH];

   if (pJob->nState == JOB_WAITING)
      Say(psz, cch, IDS_JOB_BEGINSLATER, NULL);
   else if (pJob->nState != JOB_RUNNING)
      SayEnd(pJob, psz, cch);
   else {
      /* The numbers first: a screen reader reads one line of it. */
      NetSpeedWords(pJob->pWork->cbDone, pJob->pWork->cbAll, psz, cch);
      StrCatBuffW(psz, L"\r\n", cch);
      pJob->pWork->pfnTitle(pJob->pWork, sz, COUNTOF(sz));
      StrCatBuffW(psz, sz, cch);
   }
}

/* ---- The window ---- */

static const NETJOB *
Chosen(VOID)
{
   return NetQueueGet(ListView_GetNextItem(s_hwndList, -1, LVNI_SELECTED));
}

static VOID
SetCell(INT i, INT iColumn, LPCWSTR psz)
{
   WCHAR sz[NETTITLE_CCH + 64];

   sz[0] = CHAR_NULL;
   ListView_GetItemText(s_hwndList, i, iColumn, sz, COUNTOF(sz));
   if (lstrcmp(sz, psz))
      ListView_SetItemText(s_hwndList, i, iColumn, (LPWSTR)psz);
}

static VOID
SetLine(INT i, LPCWSTR pszName, LPCWSTR pszState)
{
   LVITEM lvi;

   if (i >= ListView_GetItemCount(s_hwndList)) {
      ZeroMemory(&lvi, sizeof(lvi));
      lvi.iItem = i;
      lvi.mask = LVIF_TEXT;
      lvi.pszText = (LPWSTR)pszName;
      ListView_InsertItem(s_hwndList, &lvi);
   }
   SetCell(i, 0, pszName);
   SetCell(i, 1, pszState);
}

static VOID
Select(INT i)
{
   ListView_SetItemState(s_hwndList, i, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
   ListView_EnsureVisible(s_hwndList, i, FALSE);
}

static VOID
FillList(VOID)
{
   const NETJOB *pJob;
   WCHAR sz[NETTITLE_CCH + 64];
   INT i;

   for (i = 0; (pJob = NetQueueGet(i)) != NULL; i++) {
      SayState(pJob, sz, COUNTOF(sz));
      SetLine(i, pJob->szName, sz);
   }
   if (!i)
      SetLine(0, Say(sz, COUNTOF(sz), IDS_JOB_NONE, NULL), L"");
   if (ListView_GetNextItem(s_hwndList, -1, LVNI_SELECTED) < 0)
      Select(0);
}

/* A button that goes off does not take the keyboard with it. */
static VOID
Enable(INT id, BOOL bOn)
{
   HWND hwnd = GetDlgItem(s_hwnd, id);

   if (!bOn && GetFocus() == hwnd)
      SendMessage(s_hwnd, WM_NEXTDLGCTL, (WPARAM)s_hwndList, TRUE);
   EnableWindow(hwnd, bOn);
}

/* bNow: also if the keyboard is in the numbers. */
static VOID
ShowNumbers(BOOL bNow)
{
   HWND hwndText = GetDlgItem(s_hwnd, IDC_JOB_NUMBERS);
   const NETJOB *pJob = Chosen();
   WCHAR sz[TEXT_CCH] = L"", szBefore[TEXT_CCH];
   INT nPercent = PERCENT_UNKNOWN;

   if (pJob) {
      SayMore(pJob, sz, COUNTOF(sz));
      if (pJob->nState == JOB_DONE)
         nPercent = 100;
      else if (pJob->nState == JOB_RUNNING)
         nPercent = NetProgressPercent(pJob->pWork);
   }
   PercentBar_Set(GetDlgItem(s_hwnd, IDC_NET_PROGRESS), nPercent);
   GetWindowText(hwndText, szBefore, COUNTOF(szBefore));
   if (lstrcmp(sz, szBefore) && (bNow || GetFocus() != hwndText))
      SetWindowText(hwndText, sz);
}

static VOID
ShowAll(VOID)
{
   const NETJOB *pJob;
   WCHAR sz[64];

   FillList();
   pJob = Chosen();
   SetDlgItemText(s_hwnd, IDC_JOB_PAUSE, Say(sz, COUNTOF(sz), NetQueuePaused() ? IDS_JOB_RESUME : IDS_JOB_PAUSE, NULL));
   /* The way to a server is closed when its transfer is over. */
   Enable(IDC_JOB_OPEN, pJob && (pJob->bUpload ? pJob->pWork != NULL : pJob->pWork || pJob->nState == JOB_DONE));
   Enable(IDC_JOB_PAUSE, NetQueueBusy());
   Enable(IDC_JOB_CANCEL, pJob && pJob->pWork);
   ShowNumbers(TRUE);
}

/* In the line below, and spoken if the user is here. */
static VOID
Tell(LPCWSTR psz)
{
   HWND hwndTold = GetDlgItem(s_hwnd, IDC_NET_STATUS);

   SetWindowText(hwndTold, psz);
   if (*psz && GetActiveWindow() == s_hwnd)
      A11yTell(hwndTold);
}

/* ---- The icon ---- */

static VOID
ShowIcon(BOOL bNow)
{
   const NETJOB *pJob = NetQueueNow();
   WCHAR sz[TEXT_CCH], szState[NETTITLE_CCH + 64], szNumbers[NETPROGRESS_CCH];

   if (!bNow && GetTickCount() - s_dwTip < TIP_MS)
      return;
   s_dwTip = GetTickCount();
   if (pJob) {
      SayState(pJob, szState, COUNTOF(szState));
      NetSpeedWords(pJob->pWork->cbDone, pJob->pWork->cbAll, szNumbers, COUNTOF(szNumbers));
      wnsprintfW(sz, COUNTOF(sz), L"%.40s, %.40s, %s", pJob->szName, szState, szNumbers);
   }
   else if (s_cUnseen)
      lstrcpyn(sz, s_szUnseen, COUNTOF(sz));
   else {
      NetIconHide();
      return;
   }
   NetIconShow(s_hwnd, UM_ICON, sz);
}

/* ---- What happens ---- */

static VOID
PutAway(VOID)
{
   ShowWindow(s_hwnd, SW_HIDE);
   if (NetQueueBusy())
      return;
   s_cUnseen = 0;
   KillTimer(s_hwnd, ID_TIMER);
   NetIconHide();
   s_pOwner->pfnPutAway();
}

static VOID
OnSecond(VOID)
{
   const NETJOB *pJob = NetQueueNow();
   WCHAR sz[128];

   if (!pJob) {
      if (!IsWindowVisible(s_hwnd) && GetTickCount() - s_dwOver >= LINGER_MS)
         PutAway();
      return;
   }
   if (pJob->id != s_idSpeed) {
      NetSpeedBegin();
      s_idSpeed = pJob->id;
      s_cAgain = 0;
   }
   if (NetQueuePaused())
      NetSpeedBegin();
   NetSpeedLook(pJob->pWork->cbMoved);
   if (pJob->pWork->cAgain != s_cAgain) {
      s_cAgain = pJob->pWork->cAgain;
      Tell(Say(sz, COUNTOF(sz), IDS_JOB_AGAIN, NULL));
   }
   if (IsWindowVisible(s_hwnd))
      ShowNumbers(FALSE);
   ShowIcon(FALSE);
}

static VOID
OnOver(const NETJOB *pJob)
{
   WCHAR sz[TEXT_CCH];
   BOOL bHere = GetActiveWindow() == s_hwnd, bError = pJob->dwError != NO_ERROR;

   s_dwOver = GetTickCount();
   if (!NetQueueBusy())
      s_pOwner->pfnAllOver(pJob->nState == JOB_STOPPED);
   SayEnd(pJob, sz, COUNTOF(sz));
   ShowAll();
   Tell(sz);
   if (!bHere && pJob->nState != JOB_STOPPED) {
      s_cUnseen++;
      s_idUnseen = pJob->id;
      lstrcpyn(s_szUnseen, sz, COUNTOF(s_szUnseen));
   }
   ShowIcon(TRUE);
   if (!bHere && pJob->nState != JOB_STOPPED)
      NetIconTell(pJob->szName, sz, bError);
}

static VOID
Cancel(VOID)
{
   const NETJOB *pJob = Chosen();

   if (!pJob || (pJob = NetQueueStop(pJob->id)) == NULL)
      return;
   OnOver(pJob);
   s_pOwner->pfnOver(pJob);
}

static VOID
OpenIts(VOID)
{
   const NETJOB *pJob = Chosen();
   WCHAR sz[TEXT_CCH];

   if (!pJob)
      MessageBeep(MB_OK);
   else if (!IsWindowEnabled(GetDlgItem(s_hwnd, IDC_JOB_OPEN))) {
      SayEnd(pJob, sz, COUNTOF(sz));
      Tell(sz);
   }
   else if (pJob->bUpload)
      s_pOwner->pfnGoTo(pJob->szFolder);
   else
      NetworkShowFile(s_hwnd, pJob->szFolder);
}

static VOID
OnInit(HWND hwnd)
{
   LVCOLUMN lvc;
   RECT rc;
   INT i;

   s_hwnd = hwnd;
   s_hwndList = GetDlgItem(hwnd, IDC_JOB_LIST);
   SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)LoadIcon(hAppInstance, L"TRANSFERICON"));
   PercentBar_Begin(GetDlgItem(hwnd, IDC_NET_PROGRESS));
   ListView_SetExtendedListViewStyle(s_hwndList, LVS_EX_FULLROWSELECT);
   GetClientRect(s_hwndList, &rc);
   ZeroMemory(&lvc, sizeof(lvc));
   lvc.mask = LVCF_WIDTH | LVCF_SUBITEM;
   for (i = 0; i < 2; i++) {
      lvc.iSubItem = i;
      lvc.cx = (rc.right - GetSystemMetrics(SM_CXVSCROLL)) / 2;
      ListView_InsertColumn(s_hwndList, i, &lvc);
   }
}

static INT_PTR CALLBACK
JobsDlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
   const NMHDR *pnm;
   const NETJOB *pJob;

   if (NetIconIsNewBar(uMsg))
      return TRUE;

   switch (uMsg) {
   case WM_INITDIALOG:
      OnInit(hwnd);
      return FALSE;              /* it is not shown yet, and must not take the keyboard */

   case WM_TIMER:
      OnSecond();
      return TRUE;

   case UM_JOBOVER:
      pJob = NetQueueOver(wParam);
      if (!pJob)
         return TRUE;
      /* Where the user is, if that is the Network window; otherwise here. */
      if (s_pOwner->pfnOver(pJob)) {
         ShowAll();
         ShowIcon(TRUE);
         if (!NetQueueBusy())
            s_pOwner->pfnAllOver(FALSE);
      }
      else
         OnOver(pJob);
      return TRUE;

   case UM_ICON:
      if (NetIconIsClick(lParam))
         NetJobsShow(s_pOwner);
      return TRUE;

   case WM_NOTIFY:
      pnm = (const NMHDR *)lParam;
      if (pnm->idFrom != IDC_JOB_LIST)
         break;
      if (pnm->code == LVN_ITEMCHANGED && (((const NMLISTVIEW *)pnm)->uNewState & LVIS_SELECTED))
         ShowAll();
      else if (pnm->code == NM_CLICK && ListView_GetNextItem(s_hwndList, -1, LVNI_SELECTED) < 0)
         Select(max(0, ListView_GetNextItem(s_hwndList, -1, LVNI_FOCUSED)));
      else if (pnm->code == NM_DBLCLK)
         OpenIts();
      else if (pnm->code == LVN_KEYDOWN && ((const NMLVKEYDOWN *)pnm)->wVKey == VK_DELETE)
         Cancel();
      break;

   case WM_COMMAND:
      switch (LOWORD(wParam)) {
      case IDCANCEL:
         PutAway();
         return TRUE;
      case IDOK:
      case IDC_JOB_OPEN:
         OpenIts();
         return TRUE;
      case IDC_JOB_PAUSE:
         NetQueuePause(!NetQueuePaused());
         ShowAll();
         ShowIcon(TRUE);
         return TRUE;
      case IDC_JOB_CANCEL:
         Cancel();
         return TRUE;
      case IDC_JOB_NUMBERS:
         if (HIWORD(wParam) == EN_SETFOCUS)
            ShowNumbers(TRUE);
         return TRUE;
      }
      break;
   }
   return FALSE;
}

static BOOL
Make(const NETJOBSOWNER *pOwner)
{
   INITCOMMONCONTROLSEX icc;

   s_pOwner = pOwner;
   if (s_hwnd)
      return TRUE;
   icc.dwSize = sizeof(icc);
   icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS;
   InitCommonControlsEx(&icc);
   return CreateDialog(hAppInstance, L"NETJOBSDLG", NULL, JobsDlgProc) != NULL;
}

BOOL
NetJobsAdd(const NETJOBSOWNER *pOwner, NETJOB *pJob)
{
   WCHAR sz[] = L"";

   if (!Make(pOwner)) {
      NetProgressFree(pJob->pWork);
      LocalFree(pJob);
      return FALSE;
   }
   if (!NetQueueAdd(pJob, s_hwnd, UM_JOBOVER))
      return FALSE;
   SetTimer(s_hwnd, ID_TIMER, TIMER_MS, NULL);
   Tell(sz);
   ShowAll();
   ShowIcon(TRUE);
   return TRUE;
}

VOID
NetJobsShow(const NETJOBSOWNER *pOwner)
{
   const NETJOB *pJob;
   WPARAM id;
   BOOL bHidden;
   INT i;

   if (!Make(pOwner))
      return;
   /* On the one that runs, or that has ended unseen. */
   id = NetQueueBusy() ? NetQueueNow()->id : s_cUnseen ? s_idUnseen : 0;
   bHidden = !IsWindowVisible(s_hwnd);
   if (bHidden)
      for (i = 0; (pJob = NetQueueGet(i)) != NULL; i++)
         if (pJob->id == id)
            Select(i);
   ShowAll();
   s_cUnseen = 0;
   ShowIcon(TRUE);
   if (IsIconic(s_hwnd))
      ShowWindow(s_hwnd, SW_RESTORE);
   ShowWindow(s_hwnd, SW_SHOW);
   SetForegroundWindow(s_hwnd);
   if (bHidden)
      SendMessage(s_hwnd, WM_NEXTDLGCTL, (WPARAM)s_hwndList, TRUE);
}

BOOL
NetJobsIsShown(VOID)
{
   return s_hwnd && IsWindowVisible(s_hwnd);
}

BOOL
NetJobsKey(MSG *pMsg)
{
   /* Windows drops Enter while the button for it is off. */
   if (s_hwnd && pMsg->hwnd == s_hwndList && pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_RETURN) {
      OpenIts();
      return TRUE;
   }
   return s_hwnd && IsDialogMessage(s_hwnd, pMsg);
}

VOID
NetJobsEnd(VOID)
{
   NetIconHide();
   if (s_hwnd)
      DestroyWindow(s_hwnd);
   s_hwnd = NULL;
}
