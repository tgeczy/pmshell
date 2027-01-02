/********************************************************************

   wfsort.c

   The order in which each folder is sorted, kept from one time to the
   next, as Explorer does.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfsort.h"

#define SECTION    L"FolderSort"
#define KEY_CCH    32
#define KEY_ALL    L"All"      /* the order of the folders that have none of their own */

/* The folder's number on its drive. Some network drives have none, and nothing is kept there. */
static BOOL
KeyOf(LPCWSTR pszPath, LPWSTR pszKey)
{
   WCHAR szDir[2 * MAXPATHLEN];
   BY_HANDLE_FILE_INFORMATION bhfi;
   HANDLE hDir;
   BOOL bKnown;

   lstrcpyn(szDir, pszPath, COUNTOF(szDir));
   StripFilespec(szDir);

   hDir = CreateFile(szDir, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
      OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
   if (hDir == INVALID_HANDLE_VALUE)
      return FALSE;

   bKnown = GetFileInformationByHandle(hDir, &bhfi);
   CloseHandle(hDir);
   if (!bKnown || (!bhfi.nFileIndexHigh && !bhfi.nFileIndexLow))
      return FALSE;

   wsprintf(pszKey, L"%08lX-%08lX%08lX", bhfi.dwVolumeSerialNumber, bhfi.nFileIndexHigh, bhfi.nFileIndexLow);
   return TRUE;
}

/* An order from the file, or dwElse if it holds none that makes sense. */
static DWORD
ReadSort(LPCWSTR pszKey, DWORD dwElse)
{
   DWORD dwSort = IDD_NAME + GetPrivateProfileInt(SECTION, pszKey, dwElse - IDD_NAME, szTheINIFile);

   return dwSort >= IDD_NAME && dwSort <= IDD_FDATE ? dwSort : dwElse;
}

static VOID
WriteSort(LPCWSTR pszKey, DWORD dwSort, BOOL bAsAll)
{
   WCHAR szSort[16];

   wsprintf(szSort, L"%lu", dwSort - IDD_NAME);
   WritePrivateProfileString(SECTION, pszKey, bAsAll ? NULL : szSort, szTheINIFile);
}

VOID
SortAll(HWND hwndChild)
{
   DWORD dwSort = (DWORD)GetWindowLongPtr(hwndChild, GWL_SORT);

   WritePrivateProfileString(SECTION, NULL, NULL, szTheINIFile);
   WriteSort(KEY_ALL, dwSort, dwSort == IDD_NAME);
}

VOID
SortRemember(HWND hwndChild, DWORD dwSort)
{
   WCHAR szPath[2 * MAXPATHLEN];
   WCHAR szKey[KEY_CCH];

   GetMDIWindowText(hwndChild, szPath, COUNTOF(szPath));
   if (!KeyOf(szPath, szKey))
      return;

   WriteSort(szKey, dwSort, dwSort == ReadSort(KEY_ALL, IDD_NAME));
}

VOID
SortForFolder(HWND hwndChild, LPCWSTR pszPath, BOOL bNew)
{
   WCHAR szNew[2 * MAXPATHLEN];
   WCHAR szOld[2 * MAXPATHLEN];
   WCHAR szKey[KEY_CCH];
   DWORD dwSort;

   if (!bNew) {
      lstrcpyn(szNew, pszPath, COUNTOF(szNew));
      StripFilespec(szNew);
      GetMDIWindowText(hwndChild, szOld, COUNTOF(szOld));
      StripFilespec(szOld);
      if (!lstrcmpi(szNew, szOld))
         return;
   }

   dwSort = ReadSort(KEY_ALL, IDD_NAME);
   if (KeyOf(pszPath, szKey))
      dwSort = ReadSort(szKey, dwSort);

   /* The window that is being made takes it from dwNewSort once more. */
   dwNewSort = dwSort;
   SetWindowLongPtr(hwndChild, GWL_SORT, dwSort);

   if (!bNew && hwndChild == (HWND)SendMessage(hwndMDIClient, WM_MDIGETACTIVE, 0, 0L))
      CheckTBButton(dwSort - IDD_NAME + IDM_BYNAME);
}

/* ---- Files first ---- */

static INT s_nFilesFirst = -1;      /* not read yet */

BOOL
SortFilesFirst(VOID)
{
   if (s_nFilesFirst < 0)
      s_nFilesFirst = GetPrivateProfileInt(szSettings, L"FilesFirst", 0, szTheINIFile) != 0;
   return s_nFilesFirst;
}

static BOOL
IsOnParent(HWND hwndList)
{
   INT i = (INT)SendMessage(hwndList, LB_GETCARETINDEX, 0, 0L);
   LPXDTA lpxdta = NULL;

   return i == 0 && SendMessage(hwndList, LB_GETTEXT, i, (LPARAM)&lpxdta) != LB_ERR && lpxdta &&
      (lpxdta->dwAttrs & ATTR_PARENT);
}

static VOID
SortAgain(HWND hwnd, HWND hwndDir)
{
   HWND hwndList = GetDlgItem(hwndDir, IDCW_LISTBOX);
   BOOL bParent = IsOnParent(hwndList);
   LONG_PTR bChanged = GetWindowLongPtr(hwnd, GWL_FSCFLAG);

   SendMessage(hwndDir, FS_CHANGEDISPLAY, CD_SORT, MAKELONG((WORD)GetWindowLongPtr(hwnd, GWL_SORT), 0));

   /* A change on the disk that has still to be shown is not forgotten for that. */
   SetWindowLongPtr(hwnd, GWL_FSCFLAG, bChanged);

   /* "Up one folder" is never kept as what was selected, and is the first in any order. */
   if (bParent && SendMessage(hwndList, LB_GETCOUNT, 0, 0L) > 0) {
      SendMessage(hwndList, LB_SETSEL, FALSE, -1);
      SendMessage(hwndList, LB_SETSEL, TRUE, 0);
      SendMessage(hwndList, LB_SETCARETINDEX, 0, 0L);
   }
}

VOID
SortToggleFilesFirst(VOID)
{
   HWND hwnd, hwndDir;

   s_nFilesFirst = !SortFilesFirst();
   WritePrivateProfileString(szSettings, L"FilesFirst", s_nFilesFirst ? L"1" : L"0", szTheINIFile);

   /* Each list is put in order once more, as it is sorted now. */
   for (hwnd = GetWindow(hwndMDIClient, GW_CHILD); hwnd; hwnd = GetWindow(hwnd, GW_HWNDNEXT)) {
      hwndDir = HasDirWindow(hwnd);
      /* One that is being read is put in order when it is there. */
      if (hwndDir && GetWindowLongPtr(hwndDir, GWL_HDTA))
         SortAgain(hwnd, hwndDir);
   }
}
