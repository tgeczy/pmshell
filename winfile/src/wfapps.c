/********************************************************************

   wfapps.c

   Files that an app of the Microsoft Store opens.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfapps.h"

#include <shlwapi.h>

/* The same in src/frame.c and src/pmshell.h. */
#define PMSHELL_CLASS      L"PMShellFrame"
#define COPYDATA_OPENAPP   0x504D4F41

#define ANSWER_MS          2000

BOOL AppsOpen(LPCWSTR pszFile, LPCWSTR pszParms, LPCWSTR pszDir)
{
   WCHAR szFull[MAXPATHLEN];
   COPYDATASTRUCT cds;
   DWORD_PTR dwOpened = FALSE;
   DWORD idPMShell;
   HWND hwnd = FindWindow(PMSHELL_CLASS, NULL);

   if (hwnd == NULL || pszFile == NULL || (pszParms != NULL && *pszParms))
      return FALSE;

   if (PathIsRelative(pszFile))
   {
      if (pszDir == NULL || !*pszDir || PathCombine(szFull, pszDir, pszFile) == NULL)
         return FALSE;
      pszFile = szFull;
   }

   // Only a file that is there: names such as "cmd" are looked up elsewhere.
   if (GetFileAttributes(pszFile) == INVALID_FILE_ATTRIBUTES)
      return FALSE;

   // The app comes to the front from PMShell's hand, not ours.
   GetWindowThreadProcessId(hwnd, &idPMShell);
   AllowSetForegroundWindow(idPMShell);

   cds.dwData = COPYDATA_OPENAPP;
   cds.cbData = (lstrlen(pszFile) + 1) * sizeof(WCHAR);
   cds.lpData = (PVOID)pszFile;
   return SendMessageTimeout(hwnd, WM_COPYDATA, (WPARAM)hwndFrame, (LPARAM)&cds,
      SMTO_ABORTIFHUNG, ANSWER_MS, &dwOpened) && dwOpened;
}
