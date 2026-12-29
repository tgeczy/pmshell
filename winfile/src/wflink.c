/********************************************************************

   wflink.c

   Shortcuts to folders.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#define COBJMACROS
#include "winfile.h"
#include "wflink.h"

#include <shlobj.h>
#include <shlwapi.h>

static BOOL
ReadTarget(IShellLink *psl, LPCWSTR pszFile, LPWSTR pszOut)
{
   WCHAR szTarget[MAXPATHLEN];
   WIN32_FIND_DATA fd;
   IPersistFile *ppf;
   BOOL bRead = FALSE;

   if (FAILED(IShellLinkW_QueryInterface(psl, &IID_IPersistFile, (void **)&ppf)))
      return FALSE;

   ZeroMemory(&fd, sizeof(fd));
   szTarget[0] = CHAR_NULL;
   if (SUCCEEDED(IPersistFile_Load(ppf, pszFile, STGM_READ)))
      bRead = IShellLinkW_GetPath(psl, szTarget, MAX_PATH, &fd, 0) == S_OK;
   IPersistFile_Release(ppf);

   /* The shortcut knows what it was made for: no disk is asked about a program. */
   if (!bRead || (fd.dwFileAttributes && !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)))
      return FALSE;

   return ExpandEnvironmentStrings(szTarget, pszOut, MAXPATHLEN) <= MAXPATHLEN && PathIsDirectory(pszOut);
}

static BOOL
GetFolder(LPCWSTR pszFile, LPWSTR pszOut)
{
   WCHAR szFile[MAXPATHLEN];
   WCHAR szFull[MAXPATHLEN];
   IShellLink *psl;
   BOOL bFolder;

   /* One with a space in its name comes in quotes. */
   lstrcpyn(szFile, pszFile, COUNTOF(szFile));
   PathUnquoteSpaces(szFile);
   if (lstrcmpi(PathFindExtension(szFile), L".lnk") ||
      !GetFullPathName(szFile, COUNTOF(szFull), szFull, NULL) ||
      FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&psl)))
      return FALSE;

   bFolder = ReadTarget(psl, szFull, pszOut);
   IShellLinkW_Release(psl);
   return bFolder;
}

BOOL
LinkOpenFolder(LPCWSTR pszFile, BOOL bReplaceOpen, HWND hwndActive)
{
   WCHAR szFolder[MAXPATHLEN];
   HWND hwndNew;

   if (!GetFolder(pszFile, szFolder))
      return FALSE;

   if (!ISUNCPATH(szFolder)) {
      CreateDirWindow(szFolder, bReplaceOpen, hwndActive);
      return TRUE;
   }

   /* A folder on the network has a number, as a drive has, and always a window of its own. See SetCurrentPathOfWindow. */
   if (AddUNCDrive(szFolder) <= 0)
      return FALSE;
   hwndNew = CreateDirWindow(szFolder, FALSE, hwndActive);
   if (hwndNew)
      RefreshWindow(hwndNew, TRUE, TRUE);
   return TRUE;
}
