/********************************************************************

   wfaddress.c

   The address bar.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfaddress.h"
#include "wfmenu.h"
#include "wfshow.h"

#include <shlobj.h>
#include <shlwapi.h>

/* In wfcomman.c. */
VOID MDIClientSizeChange(HWND hwndActive, INT iFlags);

#define MARGIN       4           /* at both sides of the label */
#define RECENT_MAX   10
#define LINES_MAX    20          /* of the list, before it scrolls */

static const WCHAR c_szSetting[] = L"AddressBar";
static const WCHAR c_szSection[] = L"Addresses";

static HWND    s_hwndLabel, s_hwndCombo, s_hwndEdit;     /* the box with text is in the combo box */
static WNDPROC s_pfnEdit;
static HFONT   s_hFont;
static INT     s_cxLabel, s_cyBar;
static BOOL    s_bKept;          /* checked in the menu */
static BOOL    s_bShown;
static BOOL    s_bComeBack;      /* another program, or a message of ours, took the keyboard from it */
static BOOL    s_bChosen;        /* a line of the open list, with the mouse */
static HWND    s_hwndBefore;     /* where the keyboard was */

static HWND
GetActive(VOID)
{
   return (HWND)SendMessage(hwndMDIClient, WM_MDIGETACTIVE, 0, 0L);
}

/* Nothing for the results of a search. */
static VOID
GetFolder(HWND hwndWindow, LPWSTR pszPath)
{
   pszPath[0] = CHAR_NULL;
   if (hwndWindow && (HasTreeWindow(hwndWindow) || HasDirWindow(hwndWindow)) && hwndWindow != hwndSearch) {
      SendMessage(hwndWindow, FS_GETDIRECTORY, MAXPATHLEN, (LPARAM)pszPath);
      PathRemoveBackslash(pszPath);
   }
}

static VOID
Show(BOOL bShow)
{
   if (bShow == s_bShown || !s_hwndEdit)
      return;

   s_bShown = bShow;
   ShowWindow(s_hwndLabel, bShow ? SW_SHOW : SW_HIDE);
   ShowWindow(s_hwndCombo, bShow ? SW_SHOW : SW_HIDE);
   MDIClientSizeChange(GetActive(), TOOLBAR_FLAG | DRIVEBAR_FLAG);
}

/* One that was only wanted for a moment goes when the keyboard goes elsewhere in File Manager. */
static LRESULT CALLBACK
EditProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
   LRESULT lResult = CallWindowProc(s_pfnEdit, hwnd, uMsg, wParam, lParam);

   /* The way back, however the user came here. */
   if (uMsg == WM_SETFOCUS && (HWND)wParam != s_hwndCombo && IsChild(hwndFrame, (HWND)wParam))
      s_hwndBefore = (HWND)wParam;

   if (uMsg == WM_KILLFOCUS && (HWND)wParam != s_hwndCombo) {
      s_bComeBack = !wParam || !IsChild(hwndFrame, (HWND)wParam);
      if (!s_bComeBack && !s_bKept)
         Show(FALSE);
   }
   return lResult;
}

static VOID
TakeFont(LPCWSTR pszLabel)
{
   LOGFONT lf;
   SIZE size;
   HGDIOBJ hOld;
   HDC hdc = GetDC(hwndFrame);

   if (SystemParametersInfo(SPI_GETICONTITLELOGFONT, sizeof(lf), &lf, 0))
      s_hFont = CreateFontIndirect(&lf);

   hOld = SelectObject(hdc, s_hFont ? (HGDIOBJ)s_hFont : GetStockObject(DEFAULT_GUI_FONT));
   GetTextExtentPoint32(hdc, pszLabel, lstrlen(pszLabel), &size);
   SelectObject(hdc, hOld);
   ReleaseDC(hwndFrame, hdc);

   s_cxLabel = size.cx + 2 * MARGIN;
}

/* Made when it is first wanted. The label comes first: it names the box for a screen reader. */
static BOOL
Create(VOID)
{
   WCHAR szLabel[64] = L"";
   RECT rc;

   if (s_hwndEdit)
      return TRUE;

   LoadString(hAppInstance, IDS_ADDRESS, szLabel, COUNTOF(szLabel));
   TakeFont(szLabel);

   s_hwndLabel = CreateWindow(L"STATIC", szLabel, WS_CHILD | SS_CENTER | SS_CENTERIMAGE, 0, 0, 0, 0,
      hwndFrame, NULL, hAppInstance, NULL);
   s_hwndCombo = CreateWindow(L"COMBOBOX", NULL, WS_CHILD | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL, 0, 0, 0, 0,
      hwndFrame, (HMENU)IDC_ADDRESS, hAppInstance, NULL);
   s_hwndEdit = s_hwndCombo ? GetWindow(s_hwndCombo, GW_CHILD) : NULL;
   if (!s_hwndEdit)
      return FALSE;

   SendMessage(s_hwndLabel, WM_SETFONT, (WPARAM)s_hFont, 0L);
   SendMessage(s_hwndCombo, WM_SETFONT, (WPARAM)s_hFont, 0L);
   SendMessage(s_hwndCombo, CB_LIMITTEXT, MAXPATHLEN - 1, 0L);
   GetWindowRect(s_hwndCombo, &rc);
   s_cyBar = rc.bottom - rc.top;
   s_pfnEdit = (WNDPROC)SetWindowLongPtr(s_hwndEdit, GWLP_WNDPROC, (LONG_PTR)EditProc);
   SHAutoComplete(s_hwndEdit, SHACF_FILESYSTEM | SHACF_AUTOSUGGEST_FORCE_ON | SHACF_AUTOAPPEND_FORCE_OFF);
   return TRUE;
}

/*--------------------------------------------------------------------------*/
/* The list: the last folders that were typed, and the drives. */
/*--------------------------------------------------------------------------*/

static VOID
GetRecent(INT i, LPWSTR pszPath)
{
   WCHAR szKey[8];

   wsprintf(szKey, L"%d", i + 1);
   GetPrivateProfileString(c_szSection, szKey, L"", pszPath, MAXPATHLEN, szTheINIFile);
}

static VOID
FillList(VOID)
{
   WCHAR szPath[MAXPATHLEN];
   WCHAR szDrives[26 * 4 + 1] = L"";
   LPWSTR psz;
   INT i;

   SendMessage(s_hwndCombo, CB_RESETCONTENT, 0, 0L);
   for (i = 0; i < RECENT_MAX; i++) {
      GetRecent(i, szPath);
      if (szPath[0])
         SendMessage(s_hwndCombo, CB_ADDSTRING, 0, (LPARAM)szPath);
   }

   GetLogicalDriveStrings(COUNTOF(szDrives) - 1, szDrives);
   for (psz = szDrives; *psz; psz += lstrlen(psz) + 1)
      if (SendMessage(s_hwndCombo, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)psz) == CB_ERR)
         SendMessage(s_hwndCombo, CB_ADDSTRING, 0, (LPARAM)psz);
}

/* The newest first, and each one once. */
static VOID
Remember(LPCWSTR pszPath)
{
   WCHAR szNext[MAXPATHLEN], szHeld[MAXPATHLEN], szKey[8];
   INT i;

   lstrcpyn(szHeld, pszPath, COUNTOF(szHeld));
   for (i = 0; i < RECENT_MAX && szHeld[0]; i++) {
      GetRecent(i, szNext);
      wsprintf(szKey, L"%d", i + 1);
      WritePrivateProfileString(c_szSection, szKey, szHeld, szTheINIFile);
      if (!lstrcmpi(szNext, pszPath))
         break;
      lstrcpy(szHeld, szNext);
   }
}

/*--------------------------------------------------------------------------*/
/* Going there and back. */
/*--------------------------------------------------------------------------*/

/* The folder that is shown, whatever has been typed. */
static VOID
TellFolder(VOID)
{
   WCHAR szPath[MAXPATHLEN];

   GetFolder(GetActive(), szPath);
   SetWindowText(s_hwndEdit, szPath);
}

static VOID
Enter(VOID)
{
   if (!Create())
      return;

   FillList();
   TellFolder();
   Show(TRUE);
   SendMessage(s_hwndEdit, EM_SETSEL, 0, -1);
   SetFocus(s_hwndEdit);
}

static VOID
Leave(VOID)
{
   TellFolder();
   SetFocus(IsWindow(s_hwndBefore) && IsWindowVisible(s_hwndBefore) ? s_hwndBefore : hwndMDIClient);
}

/* What Windows has a name for, such as "shell:downloads". */
static BOOL
FindByName(LPCWSTR pszName, LPWSTR pszPath)
{
   LPITEMIDLIST pidl = NULL;
   BOOL bFound = SUCCEEDED(SHParseDisplayName(pszName, NULL, &pidl, 0, NULL)) && pidl &&
      SHGetPathFromIDList(pidl, pszPath);

   ILFree(pidl);
   return bFound;
}

/* The whole path of what was typed. FALSE if nothing was. */
static BOOL
GetTyped(LPWSTR pszPath)
{
   WCHAR szTyped[MAXPATHLEN], szWhole[MAXPATHLEN], szFolder[MAXPATHLEN];
   LPWSTR psz;
   DWORD cch;

   GetWindowText(s_hwndEdit, szTyped, COUNTOF(szTyped));
   StrTrim(szTyped, L" \t\"");
   if (!szTyped[0])
      return FALSE;

   cch = ExpandEnvironmentStrings(szTyped, szWhole, COUNTOF(szWhole));
   if (!cch || cch > COUNTOF(szWhole))
      lstrcpy(szWhole, szTyped);

   if (szWhole[1] != L':' && StrChr(szWhole, L':') && FindByName(szWhole, pszPath))
      return TRUE;

   for (psz = szWhole; *psz; psz++)
      if (*psz == L'/')
         *psz = L'\\';

   /* A drive alone, and not the folder that some program was in last on it. */
   if (szWhole[1] == L':' && !szWhole[2])
      lstrcat(szWhole, L"\\");

   GetFolder(GetActive(), szFolder);
   if (lstrlen(szFolder) + lstrlen(szWhole) + 2 > MAX_PATH || !PathCombine(pszPath, szFolder, szWhole))
      lstrcpy(pszPath, szWhole);
   PathRemoveBackslash(pszPath);
   return TRUE;
}

static VOID
Go(VOID)
{
   WCHAR szPath[MAXPATHLEN], szFile[MAXPATHLEN] = L"";
   DWORD dwAttrs;

   if (!GetTyped(szPath)) {
      Leave();
      return;
   }

   dwAttrs = GetFileAttributes(szPath);
   if (dwAttrs != INVALID_FILE_ATTRIBUTES && !(dwAttrs & FILE_ATTRIBUTE_DIRECTORY)) {
      lstrcpy(szFile, szPath);
      PathRemoveFileSpec(szPath);
   }

   /* If it cannot be opened the user is told why, and what was typed stays to be put right. */
   if (!MenuCheckFolder(szPath))
      return;

   Remember(szPath);
   SetCurrentPathOfWindow(szPath);
   TellFolder();
   if (GetFocus() == s_hwndEdit)
      Leave();

   /* Only after the folder: it is selected as the list is filled. */
   if (szFile[0] && HasDirWindow(GetActive()))
      ShowBeginFile(szFile);
}

/*--------------------------------------------------------------------------*/
/* The keys. */
/*--------------------------------------------------------------------------*/

static BOOL CALLBACK
FindList(HWND hwnd, LPARAM lParam)
{
   WCHAR szClass[64];

   if (IsWindowVisible(hwnd) && GetClassName(hwnd, szClass, COUNTOF(szClass)) &&
      !lstrcmpi(szClass, L"Auto-Suggest Dropdown"))
      *(BOOL *)lParam = TRUE;
   return !*(BOOL *)lParam;
}

static BOOL
HasListOpen(VOID)
{
   BOOL bOpen = FALSE;

   if (SendMessage(s_hwndCombo, CB_GETDROPPEDSTATE, 0, 0L))
      return TRUE;
   EnumThreadWindows(GetCurrentThreadId(), FindList, (LPARAM)&bOpen);
   return bOpen;
}

static BOOL
IsDown(INT vkKey)
{
   return GetKeyState(vkKey) < 0;
}

/* In some languages Alt+D opens a menu, and has done so since Windows 3.1. */
static BOOL
OpensMenu(WCHAR ch)
{
   HMENU hBar = GetMenu(hwndFrame);
   WCHAR szName[64];
   LPWSTR psz;
   INT i;

   for (i = 0; i < GetMenuItemCount(hBar); i++) {
      szName[0] = CHAR_NULL;
      GetMenuString(hBar, i, szName, COUNTOF(szName), MF_BYPOSITION);
      psz = StrChr(szName, L'&');
      if (psz && ChrCmpI(psz[1], ch) == 0)
         return TRUE;
   }
   return FALSE;
}

/* What Ctrl does in every box with text. All else with Ctrl is File Manager's. */
static BOOL
IsEditKey(WPARAM vkKey)
{
   return StrChr(L"ACVXZ", (WCHAR)vkKey) || (vkKey >= VK_END && vkKey <= VK_DOWN) || vkKey == VK_BACK ||
      vkKey == VK_INSERT || vkKey == VK_DELETE || vkKey == VK_CONTROL;
}

/* The same for the characters that these keys make. */
static BOOL
IsEditChar(WPARAM ch)
{
   return ch >= L' ' || ch == VK_BACK || ch == 'C' - '@' || ch == 'V' - '@' || ch == 'X' - '@' || ch == 'Z' - '@';
}

/* Alt+D, or Ctrl+L and F4, which are there in every language. All three are so in Explorer. */
static BOOL
IsWayIn(PMSG pMsg)
{
   if (!hwndFrame || !IsWindowEnabled(hwndFrame) || IsDown(VK_SHIFT))
      return FALSE;

   /* In a list that opens, the address bar too, the key opens it, as everywhere in Windows. */
   if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_F4)
      return !IsDown(VK_CONTROL) && GetFocus() != s_hwndEdit && GetFocus() != hwndDriveList;
   if (pMsg->message == WM_KEYDOWN)
      return pMsg->wParam == 'L' && IsDown(VK_CONTROL) && !IsDown(VK_MENU);
   return pMsg->message == WM_SYSKEYDOWN && pMsg->wParam == 'D' && !IsDown(VK_CONTROL) && !OpensMenu(L'D');
}

BOOL
AddressOnMessage(PMSG pMsg)
{
   if (IsWayIn(pMsg)) {
      /* Windows has to know of it, or Alt let go counts as Alt alone, and the menu bar takes the first letter. */
      DefWindowProc(pMsg->hwnd, pMsg->message, pMsg->wParam, pMsg->lParam);
      Enter();
      return TRUE;
   }

   if (!s_hwndEdit || pMsg->hwnd != s_hwndEdit)
      return FALSE;

   if (pMsg->message == WM_CHAR) {
      if (!IsEditChar(pMsg->wParam))
         return FALSE;
   } else if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_F6) {
      Leave();
      return TRUE;
   } else if (pMsg->message != WM_KEYDOWN || (pMsg->wParam >= VK_F1 && pMsg->wParam <= VK_F24)) {
      return FALSE;
   } else if (pMsg->wParam == VK_RETURN) {
      SendMessage(s_hwndCombo, CB_SHOWDROPDOWN, FALSE, 0L);
      Go();
      return TRUE;
   } else if (pMsg->wParam == VK_TAB) {
      if (IsDown(VK_CONTROL))
         return FALSE;
      Leave();
      return TRUE;
   } else if (pMsg->wParam == VK_ESCAPE && !HasListOpen()) {
      Leave();
      return TRUE;
   } else if (IsDown(VK_CONTROL)) {
      if (!IsEditKey(pMsg->wParam))
         return FALSE;
   }

   TranslateMessage(pMsg);
   DispatchMessage(pMsg);
   return TRUE;
}

/* A line is come to with one of these, and not chosen yet. */
static BOOL
IsPassing(VOID)
{
   return IsDown(VK_UP) || IsDown(VK_DOWN) || IsDown(VK_PRIOR) || IsDown(VK_NEXT) || IsDown(VK_HOME) || IsDown(VK_END);
}

BOOL
AddressOnCommand(WPARAM wParam, LPARAM lParam)
{
   if (!s_hwndCombo || (HWND)lParam != s_hwndCombo)
      return FALSE;

   /* With the mouse one click is enough. The arrow keys pass over the lines, and Enter is seen before. */
   if (HIWORD(wParam) == CBN_SELENDOK)
      s_bChosen = SendMessage(s_hwndCombo, CB_GETDROPPEDSTATE, 0, 0L) && !IsPassing();
   else if (HIWORD(wParam) == CBN_DROPDOWN)
      s_bChosen = FALSE;
   else if (HIWORD(wParam) == CBN_SELCHANGE && s_bChosen) {
      s_bChosen = FALSE;
      PostMessage(s_hwndEdit, WM_KEYDOWN, VK_RETURN, 1);
   }
   return TRUE;
}

BOOL
AddressTakeFocus(VOID)
{
   if (!s_bComeBack || !s_bShown)
      return FALSE;

   s_bComeBack = FALSE;
   SetFocus(s_hwndEdit);
   return TRUE;
}

/*--------------------------------------------------------------------------*/
/* In the main window. */
/*--------------------------------------------------------------------------*/

VOID
AddressReadSetting(HMENU hBar)
{
   s_bKept = GetPrivateProfileInt(szSettings, c_szSetting, FALSE, szTheINIFile);
   CheckMenuItem(hBar, IDM_ADDRESSBAR, MF_BYCOMMAND | (s_bKept ? MF_CHECKED : MF_UNCHECKED));
}

VOID
AddressToggle(VOID)
{
   s_bKept = !s_bKept;
   WritePrivateProfileString(szSettings, c_szSetting, s_bKept ? L"1" : L"0", szTheINIFile);
   CheckMenuItem(GetMenu(hwndFrame), IDM_ADDRESSBAR, MF_BYCOMMAND | (s_bKept ? MF_CHECKED : MF_UNCHECKED));

   if (s_bKept) {
      if (Create()) {
         FillList();
         Show(TRUE);
      }
      AddressFollow(GetActive());
   } else if (s_hwndEdit) {
      if (GetFocus() == s_hwndEdit)
         Leave();
      Show(FALSE);
   }
}

VOID
AddressPlace(LPRECT prc)
{
   /* Checked from the last time. */
   if (s_bKept && !s_hwndEdit && Create()) {
      s_bShown = TRUE;
      ShowWindow(s_hwndLabel, SW_SHOW);
      ShowWindow(s_hwndCombo, SW_SHOW);
      FillList();
      AddressFollow(GetActive());
   }
   if (!s_bShown)
      return;

   MoveWindow(s_hwndLabel, prc->left, prc->top, s_cxLabel, s_cyBar, TRUE);
   MoveWindow(s_hwndCombo, prc->left + s_cxLabel, prc->top, max(prc->right - prc->left - s_cxLabel, 0),
      s_cyBar * LINES_MAX, TRUE);
   prc->top += s_cyBar;
}

VOID
AddressFollow(HWND hwndWindow)
{
   if (s_bShown && GetFocus() != s_hwndEdit && hwndWindow == GetActive())
      TellFolder();
}
