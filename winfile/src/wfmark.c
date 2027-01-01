/********************************************************************

   wfmark.c

   Selecting and opening several files: see wfmark.h.

   The list box of Windows has Shift+F8 and then Space of its own, but it
   says nothing of it: here that is a mode with words to it.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfmark.h"
#include "wfa11y.h"
#include "wflink.h"
#include "../../src/apps/frontpass.h"

#define ASK_ABOVE       15          /* as Explorer: nobody wants a thousand windows from Ctrl+A and Enter */

static const WCHAR s_szSeveral[] = L"SeveralFiles";
static BOOL s_bOn;
static BOOL s_bMode;          /* Shift+F8 */
static UINT s_idsTold;        /* that it has just begun or ended, until the next key */
static HWND s_hwndChosen;     /* the list in which the mode has ended with several files chosen, and how many */
static LRESULT s_cChosen;
static INT s_iToggled = -1;   /* the line that Space was pressed on: its state changes, and that is told */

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

static VOID
GoThrough(HWND hwndLB, INT iItem, INT iNew, BOOL bSelect)
{
   INT i;

   if (bSelect) {
      for (i = min(iItem, iNew); i <= max(iItem, iNew); i++)
         A11ySelectQuietly(hwndLB, i);
   }
   if (iNew != iItem)
      SendMessage(hwndLB, LB_SETCARETINDEX, iNew, FALSE);
   if (bSelect)
      SendMessage(GetParent(hwndLB), WM_COMMAND,
         GET_WM_COMMAND_MPS(GetDlgCtrlID(hwndLB), hwndLB, LBN_SELCHANGE));
}

static INT
LinesShown(HWND hwndLB)
{
   RECT rc;

   GetClientRect(hwndLB, &rc);
   return max(1, rc.bottom / max(1, (INT)SendMessage(hwndLB, LB_GETITEMHEIGHT, 0, 0L)) - 1);
}

BOOL
MarkKey(HWND hwndLB, UINT vkKey)
{
   INT iItem = (INT)SendMessage(hwndLB, LB_GETCARETINDEX, 0, 0L);
   INT iLast = (INT)SendMessage(hwndLB, LB_GETCOUNT, 0, 0L) - 1;
   BOOL bShift = GetKeyState(VK_SHIFT) < 0;
   INT iNew = iItem;

   s_idsTold = 0;
   s_iToggled = -1;

   /* Who goes on choosing in the usual way has the usual Enter again. */
   if (!s_bMode && (vkKey == VK_SPACE || (vkKey >= VK_PRIOR && vkKey <= VK_DOWN)))
      s_hwndChosen = NULL;

   if (!(s_bMode || (s_bOn && GetKeyState(VK_CONTROL) < 0 && !bShift)) || GetKeyState(VK_MENU) < 0 ||
      iItem < 0 || iLast < 0)
      return FALSE;

   switch (vkKey) {
   case VK_SPACE:
      s_iToggled = iItem;
      Toggle(hwndLB, iItem);
      return TRUE;
   case VK_UP:
      iNew = max(iItem - 1, 0);
      break;
   case VK_DOWN:
      iNew = min(iItem + 1, iLast);
      break;
   case VK_PRIOR:
      iNew = max(iItem - LinesShown(hwndLB), 0);
      break;
   case VK_NEXT:
      iNew = min(iItem + LinesShown(hwndLB), iLast);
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

   GoThrough(hwndLB, iItem, iNew, bShift);
   return TRUE;
}

/* ---- One by one ---- */

static HWND
ListOf(HWND hwndActive)
{
   HWND hwndDir = hwndActive == hwndSearch ? hwndActive : HasDirWindow(hwndActive);

   return hwndDir && !IsIconic(hwndActive) ? GetDlgItem(hwndDir, IDCW_LISTBOX) : NULL;
}

VOID
MarkMode(HWND hwndActive)
{
   HWND hwndLB = ListOf(hwndActive);

   if (!hwndLB)
      return;
   if (GetFocus() != hwndLB)
      SetFocus(hwndLB);

   s_bMode = !s_bMode;
   s_hwndChosen = s_bMode ? NULL : hwndLB;
   s_cChosen = SendMessage(hwndLB, LB_GETSELCOUNT, 0, 0L);
   s_idsTold = s_bMode ? IDS_A11Y_MARKON : IDS_A11Y_MARKOFF;
   s_iToggled = -1;
   A11yLineChanged(hwndLB, (INT)SendMessage(hwndLB, LB_GETCARETINDEX, 0, 0L));
}

VOID
MarkEnd(HWND hwndActive)
{
   HWND hwndLB = ListOf(hwndActive);

   if (s_bMode && hwndLB && GetFocus() == hwndLB)
      MarkMode(hwndActive);
}

VOID
MarkMenu(HMENU hmenu, HWND hwndActive)
{
   CheckMenuItem(hmenu, IDM_MARKMODE, MF_BYCOMMAND | (s_bMode ? MF_CHECKED : MF_UNCHECKED));
   EnableMenuItem(hmenu, IDM_MARKMODE, MF_BYCOMMAND | (ListOf(hwndActive) ? MF_ENABLED : MF_GRAYED));
}

BOOL
MarkGoTo(HWND hwndLB, INT iItem)
{
   if (!s_bMode)
      return FALSE;
   SendMessage(hwndLB, LB_SETCARETINDEX, iItem, FALSE);
   return TRUE;
}

VOID
MarkWords(HWND hwndLB, INT iItem, UINT aids[2])
{
   aids[0] = s_idsTold;
   aids[1] = !s_bMode ? 0 :
      SendMessage(hwndLB, LB_GETSEL, iItem, 0L) > 0 ? IDS_A11Y_SELECTED : IDS_A11Y_NOTSELECTED;
}

BOOL
MarkTellsState(HWND hwndLB, INT iItem)
{
   return s_bMode && iItem != s_iToggled && SendMessage(hwndLB, LB_GETSEL, iItem, 0L) == 0;
}

/* ---- Enter ---- */

/* What was chosen one by one is opened as it was chosen, until an arrow key or the mouse chooses something else. */
static BOOL
IsChosenOneByOne(HWND hwndActive)
{
   HWND hwndLB = ListOf(hwndActive);

   return s_bMode || (hwndLB && hwndLB == s_hwndChosen && SendMessage(hwndLB, LB_GETSELCOUNT, 0, 0L) == s_cChosen);
}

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
   DWORD dwError;

   if (dwAttrs != INVALID_FILE_ATTRIBUTES && (dwAttrs & FILE_ATTRIBUTE_DIRECTORY)) {
      CreateDirWindow(pszFile, FALSE, hwndActive);
      return TRUE;
   }
   if (!bControl && LinkOpenFolder(pszFile, FALSE, hwndActive))
      return TRUE;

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

   if (!(s_bOn || IsChosenOneByOne(hwndActive)) || IsIconic(hwndActive) ||
      (hwndActive != hwndSearch && (!hwndDir || GetTreeFocus(hwndActive) != hwndDir)))
      return FALSE;

   /* Enter on a file when none is chosen is meant for that file. */
   if (s_bMode && SendMessage(ListOf(hwndActive), LB_GETSELCOUNT, 0, 0L) == 0)
      A11yChooseLine(ListOf(hwndActive), FALSE);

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
