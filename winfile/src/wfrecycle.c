/********************************************************************

   wfrecycle.c

   Delete puts files in the Recycle Bin, Shift+Delete does not.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "lfn.h"
#include "wfcopy.h"
#include "wfrecycle.h"

static BOOL s_bForever;

VOID RecycleAsked(VOID)
{
   s_bForever = GetKeyState(VK_SHIFT) < 0;
}

VOID RecycleNameDialog(HWND hDlg)
{
   WCHAR szName[64];

   if (s_bForever && LoadString(hAppInstance, IDS_DELETEFOREVER, szName, COUNTOF(szName)))
      SetWindowText(hDlg, szName);
}

BOOL RecycleWasAsked(HWND hDlg)
{
   HWND hwndNames = GetDlgItem(hDlg, IDD_FROM);

   return GetWindowTextLength(hwndNames) > 0 && !SendMessage(hwndNames, EM_GETMODIFY, 0, 0);
}

/* The first name in the box, and how many there are. */
static INT CountNames(HWND hDlg, LPWSTR pszFirst)
{
   WCHAR szFile[2 * MAXPATHLEN];
   HWND hwndNames = GetDlgItem(hDlg, IDD_FROM);
   INT cch = GetWindowTextLength(hwndNames) + 1;
   LPWSTR pszNames = (LPWSTR)LocalAlloc(LPTR, cch * sizeof(WCHAR));
   LPTSTR psz = pszNames;
   INT cNames = 0;

   if (pszNames == NULL)
      return 0;

   GetWindowText(hwndNames, pszNames, cch);
   while ((psz = GetNextFile(psz, szFile, MAXPATHLEN)) != NULL)
   {
      if (cNames++ == 0)
         lstrcpyn(pszFirst, szFile, MAXPATHLEN);
   }
   LocalFree(pszNames);
   return cNames;
}

VOID RecycleSayQuestion(HWND hDlg)
{
   WCHAR szFile[2 * MAXPATHLEN];
   WCHAR szFormat[128];
   WCHAR szText[MAXPATHLEN + 128];
   DWORD dwAttrs;
   UINT ids = IDS_RECYCLEMANY;
   INT cNames = RecycleWasAsked(hDlg) ? CountNames(hDlg, szFile) : 0;

   if (cNames == 1)
   {
      QualifyPath(szFile);
      dwAttrs = GetFileAttributes(szFile);

      // Of a link to a folder only the link goes.
      ids = dwAttrs != INVALID_FILE_ATTRIBUTES && (dwAttrs & FILE_ATTRIBUTE_DIRECTORY) &&
         !(dwAttrs & FILE_ATTRIBUTE_REPARSE_POINT) ? IDS_RECYCLEFOLDER : IDS_RECYCLEFILE;
   }
   if (s_bForever)
      ids += IDS_FOREVERFILE - IDS_RECYCLEFILE;

   if (cNames == 0 || !LoadString(hAppInstance, ids, szFormat, COUNTOF(szFormat)))
   {
      SetDlgDirectory(hDlg, NULL);
      return;
   }

   if (cNames == 1)
      wnsprintf(szText, COUNTOF(szText), szFormat, PathFindFileName(szFile));
   else
      wnsprintf(szText, COUNTOF(szText), szFormat, cNames);
   SetDlgItemText(hDlg, IDD_DIR, szText);
}

VOID RecycleFocus(HWND hDlg)
{
   SetFocus(GetDlgItem(hDlg, RecycleWasAsked(hDlg) ? IDOK : IDD_FROM));
}

/* What Windows wants: full paths, one after the other, and an empty one at the end. */
static LPWSTR MakeList(LPTSTR pszFiles, DWORD *pdwError)
{
   WCHAR szFile[2 * MAXPATHLEN];
   LPWSTR pszList = NULL;
   LPWSTR pszNew;
   LPTSTR psz = pszFiles;
   SIZE_T cch = 0;
   SIZE_T cchFile;

   *pdwError = ERROR_NOT_ENOUGH_MEMORY;
   while ((psz = GetNextFile(psz, szFile, MAXPATHLEN)) != NULL)
   {
      QualifyPath(szFile);
      cchFile = (SIZE_T)lstrlen(szFile) + 1;

      // The Recycle Bin takes no longer ones.
      if (cchFile > MAX_PATH)
      {
         *pdwError = ERROR_FILENAME_EXCED_RANGE;
         LocalFree(pszList);
         return NULL;
      }

      pszNew = (LPWSTR)LocalAlloc(LPTR, (cch + cchFile + 1) * sizeof(WCHAR));
      if (pszNew == NULL)
      {
         LocalFree(pszList);
         return NULL;
      }

      if (pszList != NULL)
         CopyMemory(pszNew, pszList, cch * sizeof(WCHAR));
      CopyMemory(pszNew + cch, szFile, cchFile * sizeof(WCHAR));
      LocalFree(pszList);
      pszList = pszNew;
      cch += cchFile;
   }

   *pdwError = pszList ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
   return pszList;
}

BOOL RecycleFiles(HWND hDlg, LPTSTR pszFiles)
{
   WCHAR szText[MAXMESSAGELEN];
   WCHAR szTitleText[128];
   SHFILEOPSTRUCT op;
   DWORD dwError;
   LPWSTR pszList;

   if (s_bForever)
      return FALSE;

   pszList = MakeList(pszFiles, &dwError);
   if (pszList == NULL)
   {
      LoadString(hAppInstance, IDS_COPYERROR + FUNC_DELETE, szTitleText, COUNTOF(szTitleText));
      FormatError(TRUE, szText, COUNTOF(szText), dwError);
      MessageBox(hDlg, szText, szTitleText, MB_ICONSTOP | MB_OK);
      return TRUE;
   }

   // The dialog has asked already. Windows still asks where there is no Recycle Bin, and tells of what goes wrong.
   ZeroMemory(&op, sizeof(op));
   op.hwnd = hDlg;
   op.wFunc = FO_DELETE;
   op.pFrom = pszList;
   op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING;
   SHFileOperation(&op);
   LocalFree(pszList);

   SPC_SET_HITDISK(qFreeSpace);
   return TRUE;
}
