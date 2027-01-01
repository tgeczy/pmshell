/********************************************************************

   wfnetlocal.c

   A folder of this PC beside that of the server: see wfnetlocal.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetlocal.h"
#include "wfnetplace.h"
#include "wfnetview.h"
#include "wfnetwork.h"

#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>

#define FOLDER_CCH      1024
#define GAP             8

typedef struct {
   BOOL bFolder;
   ULONGLONG cb;
   FILETIME ft;
   WCHAR szName[MAX_PATH];
} ENTRY;

static const WCHAR c_szFolderKey[] = L"NetworkLocalFolder", c_szOnKey[] = L"NetworkLocalOn";

static HWND s_hwnd, s_hwndList;
static RECT s_rcList, s_rcLabel;                /* of the server, when it has all the room */
static BOOL s_bOn;
static BOOL s_bKnown;                           /* the folder of last time has been looked for */
static WCHAR s_szFolder[FOLDER_CCH];            /* without a backslash at its end, but for "C:\\"; empty: the drives */

/* ---- Reading ---- */

static INT __cdecl
Compare(const VOID *pv1, const VOID *pv2)
{
   const ENTRY *p1 = pv1, *p2 = pv2;

   return p1->bFolder != p2->bFolder ? p2->bFolder - p1->bFolder : lstrcmpiW(p1->szName, p2->szName);
}

static VOID
MakeEntry(const WIN32_FIND_DATAW *pfd, ENTRY *pEntry)
{
   pEntry->bFolder = (pfd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
   pEntry->cb = ((ULONGLONG)pfd->nFileSizeHigh << 32) | pfd->nFileSizeLow;
   pEntry->ft = pfd->ftLastWriteTime;
   lstrcpynW(pEntry->szName, pfd->cFileName, COUNTOF(pEntry->szName));
}

/* NULL and *pbRead FALSE if it cannot be read. */
static ENTRY *
Read(INT *pc, BOOL *pbRead)
{
   WCHAR sz[FOLDER_CCH + 2];
   WIN32_FIND_DATAW fd;
   ENTRY *pEntries = NULL, *pNew;
   HANDLE hFind;
   INT c = 0, cRoom = 0;

   *pc = 0;
   lstrcpynW(sz, s_szFolder, FOLDER_CCH);
   if (sz[lstrlenW(sz) - 1] != L'\\')
      lstrcatW(sz, L"\\");
   lstrcatW(sz, L"*");
   hFind = FindFirstFileW(sz, &fd);
   *pbRead = hFind != INVALID_HANDLE_VALUE || GetLastError() == ERROR_FILE_NOT_FOUND;
   if (hFind == INVALID_HANDLE_VALUE)
      return NULL;
   do {
      if (!lstrcmpW(fd.cFileName, L".") || !lstrcmpW(fd.cFileName, L"..") ||
         (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN))
         continue;
      if (c == cRoom) {
         pNew = LocalAlloc(LMEM_FIXED, (SIZE_T)(cRoom + 256) * 2 * sizeof(ENTRY));
         if (!pNew)
            break;
         if (pEntries)
            CopyMemory(pNew, pEntries, (SIZE_T)c * sizeof(ENTRY));
         LocalFree(pEntries);
         pEntries = pNew;
         cRoom = (cRoom + 256) * 2;
      }
      MakeEntry(&fd, &pEntries[c++]);
   } while (FindNextFileW(hFind, &fd));
   FindClose(hFind);
   if (c)
      qsort(pEntries, c, sizeof(ENTRY), Compare);
   *pc = c;
   return pEntries;
}

/* ---- The list ---- */

static VOID
Add(INT i, BOOL bFolder, LPCWSTR pszName, LPCWSTR pszAbout)
{
   LVITEMW lvi;

   ZeroMemory(&lvi, sizeof(lvi));
   lvi.mask = LVIF_TEXT | LVIF_PARAM;
   lvi.iItem = i;
   lvi.pszText = (LPWSTR)pszName;
   lvi.lParam = bFolder;
   if (ListView_InsertItem(s_hwndList, &lvi) >= 0)
      ListView_SetItemText(s_hwndList, i, 1, (LPWSTR)pszAbout);
}

static VOID
AddDrives(VOID)
{
   WCHAR szDrives[26 * 4 + 1], *psz;
   INT i = 0;

   ZeroMemory(szDrives, sizeof(szDrives));
   GetLogicalDriveStringsW(COUNTOF(szDrives) - 1, szDrives);
   for (psz = szDrives; *psz; psz += lstrlenW(psz) + 1)
      Add(i++, TRUE, psz, L"");
}

/* Size and date. */
static VOID
About(const ENTRY *pEntry, LPWSTR psz, INT cch)
{
   WCHAR szDate[40];
   FILETIME ft;
   SYSTEMTIME st;

   if (pEntry->bFolder) {
      LoadString(hAppInstance, IDS_NET_FOLDER, psz, cch);
      return;
   }
   StrFormatByteSizeW((LONGLONG)pEntry->cb, psz, cch);
   if (FileTimeToLocalFileTime(&pEntry->ft, &ft) && FileTimeToSystemTime(&ft, &st) &&
      GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, szDate, COUNTOF(szDate))) {
      StrCatBuffW(psz, L", ", cch);
      StrCatBuffW(psz, szDate, cch);
   }
}

static VOID
AddFiles(VOID)
{
   WCHAR sz[NETTITLE_CCH];
   BOOL bRead;
   INT i, c;
   ENTRY *pEntries = Read(&c, &bRead);

   for (i = 0; i < c; i++) {
      About(&pEntries[i], sz, COUNTOF(sz));
      Add(i, pEntries[i].bFolder, pEntries[i].szName, sz);
   }
   LocalFree(pEntries);
   if (!c) {
      LoadString(hAppInstance, bRead ? IDS_NET_NOFILES : IDS_LOCAL_UNREADABLE, sz, COUNTOF(sz));
      Add(0, -1, sz, L"");
   }
}

static BOOL
IsFile(INT i, BOOL *pbFolder)
{
   LVITEMW lvi;

   ZeroMemory(&lvi, sizeof(lvi));
   lvi.mask = LVIF_PARAM;
   lvi.iItem = i;
   if (i < 0 || !ListView_GetItem(s_hwndList, &lvi) || lvi.lParam == -1)
      return FALSE;
   *pbFolder = lvi.lParam != 0;
   return TRUE;
}

static VOID
GetName(INT i, LPWSTR psz)
{
   psz[0] = CHAR_NULL;
   ListView_GetItemText(s_hwndList, i, 0, psz, MAX_PATH);
}

static INT
Here(VOID)
{
   return ListView_GetNextItem(s_hwndList, -1, LVNI_FOCUSED);
}

static VOID
ShowLabel(VOID)
{
   WCHAR szFormat[64], szName[2 * MAX_PATH], sz[2 * MAX_PATH + 64];
   LPCWSTR psz;
   INT c = 0;

   /* In a label an ampersand marks the next letter; two of them are one. */
   for (psz = PathFindFileNameW(s_szFolder); *psz && c < (INT)COUNTOF(szName) - 2; psz++) {
      if (*psz == L'&')
         szName[c++] = L'&';
      szName[c++] = *psz;
   }
   szName[c] = CHAR_NULL;
   LoadString(hAppInstance, s_szFolder[0] ? IDS_LOCAL_FOLDER : IDS_LOCAL_DRIVES, szFormat, COUNTOF(szFormat));
   wnsprintfW(sz, COUNTOF(sz), szFormat, szName);
   SetDlgItemText(s_hwnd, IDC_LOCAL_LABEL, sz);
}

/* The keyboard goes to this name, or to the first line. */
static VOID
Fill(LPCWSTR pszName)
{
   WCHAR sz[MAX_PATH];
   INT i, iSelect = 0;

   SendMessage(s_hwndList, WM_SETREDRAW, FALSE, 0);
   ListView_DeleteAllItems(s_hwndList);
   if (s_szFolder[0])
      AddFiles();
   else
      AddDrives();
   for (i = ListView_GetItemCount(s_hwndList) - 1; i > 0; i--) {
      GetName(i, sz);
      if (lstrcmpiW(sz, pszName) == 0)
         iSelect = i;
   }
   ListView_SetItemState(s_hwndList, iSelect, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
   SendMessage(s_hwndList, WM_SETREDRAW, TRUE, 0);
   ListView_EnsureVisible(s_hwndList, iSelect, FALSE);
   ShowLabel();
}

static VOID
GoTo(LPCWSTR pszFolder, LPCWSTR pszName)
{
   WCHAR szName[MAX_PATH];

   lstrcpynW(szName, pszName, COUNTOF(szName));
   if (pszFolder != s_szFolder)
      lstrcpynW(s_szFolder, pszFolder, COUNTOF(s_szFolder));
   WritePrivateProfileString(szSettings, c_szFolderKey, s_szFolder, szTheINIFile);
   Fill(szName);
}

static BOOL
PathOf(INT i, LPWSTR pszPath)
{
   WCHAR szName[MAX_PATH];

   GetName(i, szName);
   if (lstrlenW(s_szFolder) + lstrlenW(szName) + 2 > FOLDER_CCH)
      return FALSE;
   lstrcpyW(pszPath, s_szFolder);
   if (pszPath[0] && pszPath[lstrlenW(pszPath) - 1] != L'\\')
      lstrcatW(pszPath, L"\\");
   lstrcatW(pszPath, szName);
   return TRUE;
}

/* ---- The two halves ---- */

static VOID
SetColumns(HWND hwndList)
{
   RECT rc;
   INT cx;

   GetClientRect(hwndList, &rc);
   cx = rc.right;
   if (!(GetWindowLong(hwndList, GWL_STYLE) & WS_VSCROLL))
      cx -= GetSystemMetrics(SM_CXVSCROLL);
   ListView_SetColumnWidth(hwndList, 0, s_bOn ? cx * 3 / 5 : cx / 2);
   ListView_SetColumnWidth(hwndList, 1, s_bOn ? cx - cx * 3 / 5 : cx / 2);
}

static VOID
Place(INT id, const RECT *prc, BOOL bRight)
{
   INT cx = (prc->right - prc->left - GAP) / 2;

   MoveWindow(GetDlgItem(s_hwnd, id), bRight ? prc->right - cx : prc->left, prc->top,
      s_bOn ? cx : prc->right - prc->left, prc->bottom - prc->top, TRUE);
}

static VOID
Arrange(VOID)
{
   HWND hwndLabel = GetDlgItem(s_hwnd, IDC_LOCAL_LABEL);

   Place(IDC_NET_LIST, &s_rcList, FALSE);
   Place(IDC_NET_LABEL, &s_rcLabel, FALSE);
   if (s_bOn) {
      Place(IDC_LOCAL_LIST, &s_rcList, TRUE);
      Place(IDC_LOCAL_LABEL, &s_rcLabel, TRUE);
   }
   /* One that is off takes no letter with Alt, either. */
   EnableWindow(s_hwndList, s_bOn);
   EnableWindow(hwndLabel, s_bOn);
   ShowWindow(s_hwndList, s_bOn ? SW_SHOW : SW_HIDE);
   ShowWindow(hwndLabel, s_bOn ? SW_SHOW : SW_HIDE);
   SetColumns(GetDlgItem(s_hwnd, IDC_NET_LIST));
   SetColumns(s_hwndList);
   CheckDlgButton(s_hwnd, IDC_NET_LOCAL, s_bOn ? BST_CHECKED : BST_UNCHECKED);
}

static VOID
RectOf(INT id, RECT *prc)
{
   GetWindowRect(GetDlgItem(s_hwnd, id), prc);
   MapWindowPoints(NULL, s_hwnd, (POINT *)prc, 2);
}

/* Not before it is wanted: a network drive that is off takes its time. */
static VOID
FillFirst(VOID)
{
   if (!s_bKnown) {
      s_bKnown = TRUE;
      GetPrivateProfileString(szSettings, c_szFolderKey, L"?", s_szFolder, COUNTOF(s_szFolder), szTheINIFile);
      if (s_szFolder[0] && !PathIsDirectoryW(s_szFolder) &&
         SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL, 0, s_szFolder) != S_OK)
         s_szFolder[0] = CHAR_NULL;
   }
   Fill(L"");
}

VOID
NetLocalInit(HWND hwnd)
{
   LVCOLUMNW lvc;
   INT i;

   s_hwnd = hwnd;
   s_hwndList = GetDlgItem(hwnd, IDC_LOCAL_LIST);
   RectOf(IDC_NET_LIST, &s_rcList);
   RectOf(IDC_NET_LABEL, &s_rcLabel);
   ListView_SetExtendedListViewStyle(s_hwndList, LVS_EX_FULLROWSELECT);
   ZeroMemory(&lvc, sizeof(lvc));
   lvc.mask = LVCF_WIDTH | LVCF_SUBITEM;
   for (i = 0; i < 2; i++) {
      lvc.iSubItem = i;
      lvc.cx = 100;
      ListView_InsertColumn(s_hwndList, i, &lvc);
   }
   s_bOn = GetPrivateProfileInt(szSettings, c_szOnKey, FALSE, szTheINIFile) != 0;
   if (s_bOn)
      FillFirst();
   Arrange();
}

BOOL
NetLocalIsOn(VOID)
{
   return s_bOn;
}

VOID
NetLocalTurn(BOOL bOn)
{
   if (bOn == s_bOn)
      return;
   s_bOn = bOn;
   WritePrivateProfileString(szSettings, c_szOnKey, bOn ? L"1" : L"0", szTheINIFile);
   if (bOn)
      FillFirst();
   else if (GetFocus() == s_hwndList)
      SendMessage(s_hwnd, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(s_hwnd, IDC_NET_LIST), TRUE);
   Arrange();
}

BOOL
NetLocalHasKeyboard(VOID)
{
   return s_bOn && GetFocus() == s_hwndList;
}

LPCWSTR
NetLocalFolder(VOID)
{
   return s_szFolder;
}

BOOL
NetLocalIsChosen(VOID)
{
   BOOL bFolder;

   return s_bOn && s_szFolder[0] && IsFile(ListView_GetNextItem(s_hwndList, -1, LVNI_SELECTED), &bFolder);
}

LPWSTR
NetLocalChosen(VOID)
{
   WCHAR sz[FOLDER_CCH];
   LPWSTR psz = NULL, pszTo = NULL;
   SIZE_T cch = 1;
   INT i, nRound;

   if (!NetLocalIsChosen())
      return NULL;
   /* First how long it is, and then the paths. */
   for (nRound = 0; nRound < 2; nRound++) {
      for (i = -1; (i = ListView_GetNextItem(s_hwndList, i, LVNI_SELECTED)) >= 0;) {
         if (!PathOf(i, sz))
            continue;
         if (!nRound)
            cch += lstrlenW(sz) + 1;
         else {
            lstrcpyW(pszTo, sz);
            pszTo += lstrlenW(sz) + 1;
         }
      }
      if (!nRound) {
         psz = pszTo = LocalAlloc(LPTR, cch * sizeof(WCHAR));
         if (!psz)
            return NULL;
      }
   }
   return psz;
}

VOID
NetLocalEnter(VOID)
{
   WCHAR sz[FOLDER_CCH], szAll[FOLDER_CCH + 2];
   WIN32_FIND_DATAW fd;
   HANDLE hFind;
   INT i = Here();
   BOOL bFolder;

   if (!IsFile(i, &bFolder))
      NetLocalUp();                 /* "This folder is empty." */
   else if (!PathOf(i, sz))
      MessageBeep(MB_OK);
   else if (!bFolder)
      NetViewOpen(s_hwnd, sz, VIEW_OPEN);
   else {
      wnsprintfW(szAll, COUNTOF(szAll), sz[lstrlenW(sz) - 1] == L'\\' ? L"%s*" : L"%s\\*", sz);
      hFind = FindFirstFileW(szAll, &fd);
      if (hFind != INVALID_HANDLE_VALUE)
         FindClose(hFind);
      else if (GetLastError() != ERROR_FILE_NOT_FOUND) {
         NetworkShowError(s_hwnd, IDS_NET_CANNOTOPEN, GetLastError(), sz);
         return;
      }
      GoTo(sz, L"");
   }
}

VOID
NetLocalUp(VOID)
{
   WCHAR szUp[FOLDER_CCH], szFrom[MAX_PATH];

   if (!s_szFolder[0]) {
      MessageBeep(MB_OK);
      return;
   }
   lstrcpynW(szFrom, PathIsRootW(s_szFolder) ? s_szFolder : PathFindFileNameW(s_szFolder), COUNTOF(szFrom));
   lstrcpynW(szUp, s_szFolder, COUNTOF(szUp));
   if (PathIsRootW(szUp) || !PathRemoveFileSpecW(szUp))
      szUp[0] = CHAR_NULL;
   GoTo(szUp, szFrom);
}

VOID
NetLocalSelectAll(VOID)
{
   ListView_SetItemState(s_hwndList, -1, LVIS_SELECTED, LVIS_SELECTED);
}

VOID
NetLocalCame(LPCWSTR pszPath)
{
   WCHAR sz[FOLDER_CCH];
   WIN32_FIND_DATAW fd;
   ENTRY entry, other;
   HANDLE hFind;
   BOOL bFolder;
   INT i, c, nOrder = 1;

   lstrcpynW(sz, pszPath, COUNTOF(sz));
   if (!s_bOn || !s_szFolder[0] || !PathRemoveFileSpecW(sz) || lstrcmpiW(sz, s_szFolder))
      return;
   hFind = FindFirstFileW(pszPath, &fd);
   if (hFind == INVALID_HANDLE_VALUE)
      return;
   FindClose(hFind);
   if (!IsFile(0, &bFolder)) {
      Fill(L"");                    /* "This folder is empty." */
      return;
   }
   MakeEntry(&fd, &entry);
   About(&entry, sz, COUNTOF(sz));
   c = ListView_GetItemCount(s_hwndList);
   for (i = 0; i < c; i++) {
      IsFile(i, &other.bFolder);
      GetName(i, other.szName);
      nOrder = Compare(&other, &entry);
      if (nOrder >= 0)
         break;
   }
   if (i < c && !nOrder) {
      ListView_SetItemText(s_hwndList, i, 1, sz);
   }
   else
      Add(i, entry.bFolder, entry.szName, sz);
}

VOID
NetLocalRefresh(VOID)
{
   WCHAR sz[MAX_PATH];

   if (!s_bOn)
      return;
   GetName(Here(), sz);
   Fill(sz);
}

VOID
NetLocalKeepLine(VOID)
{
   INT i = Here();

   if (ListView_GetNextItem(s_hwndList, -1, LVNI_SELECTED) < 0)
      ListView_SetItemState(s_hwndList, max(i, 0), LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
}
