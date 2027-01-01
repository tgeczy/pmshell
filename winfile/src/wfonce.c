/********************************************************************

   wfonce.c

   One window for one place.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfonce.h"
#include "wfshow.h"

#include <shlwapi.h>

#define COPYDATA_ONCE   0x504D4F31
#define ONCE_ISHERE     0x504D4F32      /* no other program's answer to a message it does not know */
#define ANSWER_MS       2000

static WCHAR s_chBegan;                 /* ONCE_DRIVES or ONCE_LAST, if it began so */
static WCHAR s_szBegan[MAXPATHLEN];     /* and the folder it showed then */
static BOOL  s_bToDrives;

/*--------------------------------------------------------------------------*/
/* The one that is to open. */
/*--------------------------------------------------------------------------*/

BOOL
OnceGoTo(WCHAR chWhat, LPCWSTR pszPath)
{
   WCHAR szAsk[MAXPATHLEN + 1];
   COPYDATASTRUCT cds;
   DWORD_PTR dwAnswer;
   DWORD idProcess;
   HWND hwnd = NULL;

   szAsk[0] = chWhat;
   szAsk[1] = CHAR_NULL;
   if (pszPath && !GetFullPathName(pszPath, MAXPATHLEN, szAsk + 1, NULL))
      return FALSE;

   cds.dwData = COPYDATA_ONCE;
   cds.cbData = (lstrlen(szAsk) + 1) * sizeof(WCHAR);
   cds.lpData = szAsk;

   while ((hwnd = FindWindowEx(NULL, hwnd, szFrameClass, NULL)) != NULL) {
      /* We were started by a key or a click, and may hand on the right to be in front. */
      GetWindowThreadProcessId(hwnd, &idProcess);
      AllowSetForegroundWindow(idProcess);
      if (SendMessageTimeout(hwnd, WM_COPYDATA, 0, (LPARAM)&cds, SMTO_ABORTIFHUNG, ANSWER_MS, &dwAnswer) &&
          dwAnswer == ONCE_ISHERE)
         return TRUE;
   }
   return FALSE;
}

/*--------------------------------------------------------------------------*/
/* The one that is open. */
/*--------------------------------------------------------------------------*/

static VOID
GetFolder(HWND hwndChild, LPWSTR pszOut)
{
   pszOut[0] = CHAR_NULL;
   SendMessage(hwndChild, FS_GETDIRECTORY, MAXPATHLEN, (LPARAM)pszOut);
}

/* TRUE if there is a list of files with all of them. */
static BOOL
HasAllFiles(HWND hwndChild)
{
   WCHAR szSpec[MAXPATHLEN] = L"";
   HWND hwndDir = HasDirWindow(hwndChild);

   if (!hwndDir)
      return FALSE;
   SendMessage(hwndDir, FS_GETFILESPEC, COUNTOF(szSpec), (LPARAM)szSpec);
   return !lstrcmp(szSpec, szStarDotStar);
}

/* The window of a folder, the current one first. pszFolder ends in a backslash. */
static HWND
FindFolder(LPCWSTR pszFolder, BOOL bAllFiles)
{
   WCHAR szHere[MAXPATHLEN];
   HWND hwnd;

   for (hwnd = GetWindow(hwndMDIClient, GW_CHILD); hwnd; hwnd = GetWindow(hwnd, GW_HWNDNEXT)) {
      /* The title of an icon has an owner. */
      if (GetWindow(hwnd, GW_OWNER) || hwnd == hwndSearch)
         continue;

      GetFolder(hwnd, szHere);
      if (!lstrcmpi(szHere, pszFolder) && (!bAllFiles || HasAllFiles(hwnd)))
         return hwnd;
   }
   return NULL;
}

static HWND
GetCurrent(VOID)
{
   return (HWND)SendMessage(hwndMDIClient, WM_MDIGETACTIVE, 0, 0L);
}

static VOID
ComeForward(HWND hwndChild)
{
   if (IsIconic(hwndFrame))
      ShowWindow(hwndFrame, SW_RESTORE);
   if (IsIconic(hwndChild))
      SendMessage(hwndMDIClient, WM_MDIRESTORE, (WPARAM)hwndChild, 0L);
   if (hwndChild != GetCurrent())
      SendMessage(hwndMDIClient, WM_MDIACTIVATE, (WPARAM)hwndChild, 0L);
   SetForegroundWindow(hwndFrame);
}

/* To where it began, if it is still there. */
static BOOL
GoToBeginning(WCHAR chWhat)
{
   WCHAR szHere[MAXPATHLEN];
   HWND hwnd = GetCurrent();

   if (!hwnd || hwnd == hwndSearch || chWhat != s_chBegan)
      return FALSE;

   GetFolder(hwnd, szHere);
   if (lstrcmpi(szHere, s_szBegan))
      return FALSE;

   if (chWhat != ONCE_DRIVES || !bDriveBar) {
      ComeForward(hwnd);
      return TRUE;
   }

   /* On its way to the front the keyboard goes there at once, and nothing else is read out before. */
   s_bToDrives = TRUE;
   ComeForward(hwnd);
   s_bToDrives = FALSE;
   if (GetFocus() != hwndDriveBar)
      SetFocus(hwndDriveBar);
   return TRUE;
}

static BOOL
GoToFolder(WCHAR chWhat, LPCWSTR pszPath)
{
   WCHAR szFolder[MAXPATHLEN + 1];
   WCHAR szPath[MAXPATHLEN];
   HWND hwnd;

   lstrcpyn(szFolder, pszPath, MAXPATHLEN);
   if (chWhat == ONCE_SELECT) {
      PathRemoveBackslash(szFolder);
      PathRemoveFileSpec(szFolder);
   }
   AddBackslash(szFolder);

   /* A file is to be shown there, or may be named in a moment. */
   hwnd = FindFolder(szFolder, chWhat != ONCE_PLACE);
   if (!hwnd)
      return FALSE;

   ComeForward(hwnd);
   if (chWhat == ONCE_FOLDER)
      ShowBegin(pszPath);
   else if (chWhat == ONCE_SELECT) {
      lstrcpyn(szPath, pszPath, COUNTOF(szPath));
      ShowBeginFile(szPath);
   }
   return TRUE;
}

BOOL
OnceOnMessage(UINT uMsg, LPARAM lParam, LRESULT *plResult)
{
   const COPYDATASTRUCT *pcds = (const COPYDATASTRUCT *)lParam;
   LPCWSTR psz;
   DWORD cch;
   BOOL bHere;

   if (uMsg != WM_COPYDATA || pcds->dwData != COPYDATA_ONCE)
      return FALSE;

   *plResult = 0;
   psz = (LPCWSTR)pcds->lpData;
   cch = pcds->cbData / sizeof(WCHAR);

   /* With a dialog open, or not up yet, it is not where one could go. */
   if (!psz || cch < 2 || cch > MAXPATHLEN + 1 || psz[cch - 1] || !IsWindowVisible(hwndFrame) || !IsWindowEnabled(hwndFrame))
      return TRUE;

   bHere = psz[1] ? GoToFolder(psz[0], psz + 1) : GoToBeginning(psz[0]);
   *plResult = bHere ? ONCE_ISHERE : 0;
   return TRUE;
}

VOID
OnceBegan(WCHAR chWhat)
{
   HWND hwnd = GetCurrent();

   if (!hwnd)
      return;
   s_chBegan = chWhat;
   GetFolder(hwnd, s_szBegan);
}

BOOL
OnceTakeFocus(VOID)
{
   if (!s_bToDrives)
      return FALSE;

   SetFocus(hwndDriveBar);
   return TRUE;
}
