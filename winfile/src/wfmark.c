/********************************************************************

   wfmark.c

   Selecting and opening several files: see wfmark.h.

   The list box of Windows has a way of its own for the keyboard, Shift+F8
   and then Space, that hardly anybody knows. It works as before.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfmark.h"
#include "wflink.h"
#include "../../src/apps/frontpass.h"

#define ASK_ABOVE       15          /* as Explorer: nobody wants a thousand windows from Ctrl+A and Enter */

static const WCHAR s_szSeveral[] = L"SeveralFiles";
static BOOL s_bOn;

VOID
MarkReadSettings(VOID)
{
   s_bOn = GetPrivateProfileInt(szSettings, s_szSeveral, FALSE, szTheINIFile);
}

BOOL
MarkIsOn(VOID)
{
   return s_bOn;
}

VOID
MarkTurnOn(BOOL bOn)
{
   s_bOn = bOn;
   WritePrivateProfileString(szSettings, s_szSeveral, bOn ? L"1" : L"0", szTheINIFile);
}

/* ---- The keys ---- */

/* LB_SETSEL would also tell of the line as if the keyboard came to it once more. */
static VOID
Toggle(HWND hwndLB, INT iItem)
{
   BOOL bSelect = SendMessage(hwndLB, LB_GETSEL, iItem, 0L) <= 0;

   if (iItem <= 0xFFFF)
      SendMessage(hwndLB, LB_SELITEMRANGE, bSelect, MAKELPARAM(iItem, iItem));
   else
      SendMessage(hwndLB, LB_SETSEL, bSelect, iItem);

   SendMessage(GetParent(hwndLB), WM_COMMAND,
      GET_WM_COMMAND_MPS(GetDlgCtrlID(hwndLB), hwndLB, LBN_SELCHANGE));
   NotifyWinEvent(bSelect ? EVENT_OBJECT_SELECTIONADD : EVENT_OBJECT_SELECTIONREMOVE, hwndLB, OBJID_CLIENT, iItem + 1);
}

BOOL
MarkKey(HWND hwndLB, UINT vkKey)
{
   INT iItem = (INT)SendMessage(hwndLB, LB_GETCARETINDEX, 0, 0L);
   INT iLast = (INT)SendMessage(hwndLB, LB_GETCOUNT, 0, 0L) - 1;
   INT iNew = iItem;

   if (!s_bOn || GetKeyState(VK_CONTROL) >= 0 || GetKeyState(VK_SHIFT) < 0 || GetKeyState(VK_MENU) < 0 ||
      iItem < 0 || iLast < 0)
      return FALSE;

   switch (vkKey) {
   case VK_SPACE:
      Toggle(hwndLB, iItem);
      return TRUE;
   case VK_UP:
      iNew = max(iItem - 1, 0);
      break;
   case VK_DOWN:
      iNew = min(iItem + 1, iLast);
      break;
   case VK_HOME:
      iNew = 0;
      break;
   case VK_END:
      iNew = iLast;
      break;
   default:
      return FALSE;
   }

   if (iNew != iItem)
      SendMessage(hwndLB, LB_SETCARETINDEX, iNew, FALSE);
   return TRUE;
}

/* ---- Enter ---- */

static INT
CountFiles(LPWSTR pszFiles)
{
   WCHAR szFile[MAXPATHLEN];
   INT cFiles = 0;

   while ((pszFiles = GetNextFile(pszFiles, szFile, COUNTOF(szFile))) != NULL)
      cFiles++;
   return cFiles;
}

static BOOL
IsMeant(INT cFiles)
{
   WCHAR szFormat[128], szText[160], szCaption[64];

   if (cFiles <= ASK_ABOVE)
      return TRUE;

   LoadString(hAppInstance, IDS_OPENMANY, szFormat, COUNTOF(szFormat));
   LoadString(hAppInstance, IDS_WINFILE, szCaption, COUNTOF(szCaption));
   wsprintf(szText, szFormat, cFiles);
   return MessageBox(hwndFrame, szText, szCaption, MB_YESNO | MB_ICONQUESTION) == IDYES;
}

/* A folder gets a window of its own; the one that is open stays. FALSE if the user has been told of an error. */
static BOOL
OpenOne(HWND hwndActive, LPWSTR pszFile, BOOL bShift, BOOL bControl, BOOL *pbStarted)
{
   DWORD dwAttrs = GetFileAttributes(pszFile);
   WCHAR szFolder[MAXPATHLEN];
   DWORD dwError;

   if (dwAttrs != INVALID_FILE_ATTRIBUTES && (dwAttrs & FILE_ATTRIBUTE_DIRECTORY)) {
      CreateDirWindow(pszFile, FALSE, hwndActive);
      return TRUE;
   }
   if (!bControl && LinkGetFolder(pszFile, szFolder)) {
      CreateDirWindow(szFolder, FALSE, hwndActive);
      return TRUE;
   }

   FrontPass_Give();
   dwError = ExecProgram(pszFile, szNULL, NULL, bShift, bControl);
   if (dwError)
      MyMessageBox(hwndFrame, IDS_EXECERRTITLE, dwError, MB_OK | MB_ICONEXCLAMATION | MB_SYSTEMMODAL);
   else
      *pbStarted = TRUE;
   return dwError == 0;
}

BOOL
MarkOpen(HWND hwndActive)
{
   HWND hwndDir = HasDirWindow(hwndActive);
   BOOL bShift = GetKeyState(VK_SHIFT) < 0, bControl = GetKeyState(VK_CONTROL) < 0;
   WCHAR szFile[MAXPATHLEN + 2];
   LPWSTR pszFiles, psz;
   BOOL bStarted = FALSE;
   INT cFiles;

   if (!s_bOn || IsIconic(hwndActive) ||
      (hwndActive != hwndSearch && (!hwndDir || GetTreeFocus(hwndActive) != hwndDir)))
      return FALSE;

   pszFiles = (LPWSTR)SendMessage(hwndActive, FS_GETSELECTION, 4, 0L);
   cFiles = pszFiles ? CountFiles(pszFiles) : 0;

   if (cFiles > 1 && IsMeant(cFiles)) {
      SetWindowDirectory();
      psz = pszFiles;
      while ((psz = GetNextFile(psz, szFile, COUNTOF(szFile) - 2)) != NULL &&
         OpenOne(hwndActive, szFile, bShift, bControl, &bStarted))
         ;
      if (bStarted && bMinOnRun)
         PostMessage(hwndFrame, WM_SYSCOMMAND, SC_MINIMIZE, 0L);
   }

   LocalFree(pszFiles);
   return cFiles > 1;
}
