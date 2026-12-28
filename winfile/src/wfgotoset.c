/********************************************************************

   wfgotoset.c

   The drives that Go To looks through.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfgotoset.h"
#include "wflabels.h"

#include <commctrl.h>
#include <shlwapi.h>

#define ROOT_CCH    4       /* "c:\" */

/*
 * Up to version 0.5.0 both settings were written empty if the folders had
 * not been read. No user writes the punctuation that way, so then neither
 * of them means anything.
 */
VOID
GotoReadSettings(VOID)
{
   WCHAR szDefault[MAX_PATH];

   if (!GetWindowsDirectory(szDefault, COUNTOF(szDefault)))
      lstrcpy(szDefault, L"c:\\");
   szDefault[ROOT_CCH - 1] = CHAR_NULL;

   GetPrivateProfileString(szSettings, szGotoCachePunctuation, L"", szPunctuation, MAXPATHLEN, szTheINIFile);
   GetPrivateProfileString(szSettings, szCachedPath, szDefault, szCachedPathIni, MAXPATHLEN, szTheINIFile);

   if (!szPunctuation[0]) {
      lstrcpy(szPunctuation, L"- _.");
      if (!szCachedPathIni[0])
         lstrcpy(szCachedPathIni, szDefault);
   }
}

/* The next part of a list with semicolons; NULL after the last. */
static LPCWSTR
NextPart(LPCWSTR psz, LPWSTR pszPart, INT cchPart)
{
   LPCWSTR pszEnd;

   while (*psz == L';')
      psz++;
   if (!*psz)
      return NULL;

   pszEnd = StrChrW(psz, L';');
   if (!pszEnd)
      pszEnd = psz + lstrlen(psz);
   lstrcpyn(pszPart, psz, min(cchPart, (INT)(pszEnd - psz) + 1));
   return pszEnd;
}

/* "c:" and "c:\" are the drive; anything else is a folder. */
static BOOL
IsRoot(LPCWSTR pszPath)
{
   return pszPath[0] && pszPath[1] == L':' && (!pszPath[2] || (pszPath[2] == L'\\' && !pszPath[3]));
}

static BOOL
IsDriveChosen(WCHAR chDrive)
{
   WCHAR szPart[MAXPATHLEN];
   LPCWSTR psz = szCachedPathIni;

   while ((psz = NextPart(psz, szPart, COUNTOF(szPart))) != NULL) {
      if (IsRoot(szPart) && ChrCmpIW(szPart[0], chDrive) == 0)
         return TRUE;
   }
   return FALSE;
}

/* The letter of a drive goes with its line; a folder has 0. */
static VOID
AddLine(HWND hwndList, LPWSTR pszText, WCHAR chDrive, BOOL bChecked)
{
   LVITEM lvi;

   ZeroMemory(&lvi, sizeof(lvi));
   lvi.mask = LVIF_TEXT | LVIF_PARAM;
   lvi.iItem = ListView_GetItemCount(hwndList);
   lvi.pszText = pszText;
   lvi.lParam = chDrive;
   lvi.iItem = ListView_InsertItem(hwndList, &lvi);
   if (lvi.iItem >= 0)
      ListView_SetCheckState(hwndList, lvi.iItem, bChecked);
}

VOID
GotoFillDrives(HWND hwndList)
{
   INITCOMMONCONTROLSEX icc;
   WCHAR szText[MAXPATHLEN], szLabel[MAX_PATH];
   LPCWSTR psz = szCachedPathIni;
   DWORD dwDrives = GetLogicalDrives();
   LVCOLUMN lvc;
   RECT rc;
   INT i;

   icc.dwSize = sizeof(icc);
   icc.dwICC = ICC_LISTVIEW_CLASSES;
   InitCommonControlsEx(&icc);

   GetClientRect(hwndList, &rc);
   ZeroMemory(&lvc, sizeof(lvc));
   lvc.mask = LVCF_WIDTH;
   lvc.cx = rc.right - GetSystemMetrics(SM_CXVSCROLL);
   ListView_InsertColumn(hwndList, 0, &lvc);
   ListView_SetExtendedListViewStyle(hwndList, LVS_EX_CHECKBOXES);

   for (i = 0; i < 26; i++) {
      if (!(dwDrives & (1 << i)))
         continue;

      wnsprintfW(szText, COUNTOF(szText), L"%c:", L'A' + i);
      if (LabelsGet(i, szLabel, COUNTOF(szLabel)) && szLabel[0])
         wnsprintfW(szText, COUNTOF(szText), L"%c: %s", L'A' + i, szLabel);
      AddLine(hwndList, szText, (WCHAR)(L'A' + i), IsDriveChosen((WCHAR)(L'A' + i)));
   }

   /* What is chosen stays in the list, also a drive that is not connected now. */
   while ((psz = NextPart(psz, szText, COUNTOF(szText))) != NULL) {
      if (!IsRoot(szText) || PathGetDriveNumberW(szText) < 0 || !(dwDrives & (1 << PathGetDriveNumberW(szText))))
         AddLine(hwndList, szText, 0, TRUE);
   }

   ListView_SetItemState(hwndList, 0, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
}

BOOL
GotoSaveDrives(HWND hwndList)
{
   WCHAR szAll[MAXPATHLEN] = L"", szText[MAXPATHLEN];
   LVITEM lvi;
   INT i;

   for (i = 0; i < ListView_GetItemCount(hwndList); i++) {
      if (!ListView_GetCheckState(hwndList, i))
         continue;

      ZeroMemory(&lvi, sizeof(lvi));
      lvi.mask = LVIF_TEXT | LVIF_PARAM;
      lvi.iItem = i;
      lvi.pszText = szText;
      lvi.cchTextMax = COUNTOF(szText);
      ListView_GetItem(hwndList, &lvi);
      if (lvi.lParam)
         wnsprintfW(szText, COUNTOF(szText), L"%c:\\", (WCHAR)lvi.lParam);

      if (lstrlen(szAll) + lstrlen(szText) + 2 > (INT)COUNTOF(szAll))
         break;
      if (szAll[0])
         StrCatBuffW(szAll, L";", COUNTOF(szAll));
      StrCatBuffW(szAll, szText, COUNTOF(szAll));
   }

   if (lstrcmpi(szAll, szCachedPathIni) == 0)
      return FALSE;

   lstrcpy(szCachedPathIni, szAll);
   WritePrivateProfileString(szSettings, szCachedPath, szCachedPathIni, szTheINIFile);
   WritePrivateProfileString(szSettings, szGotoCachePunctuation, szPunctuation, szTheINIFile);
   return TRUE;
}
