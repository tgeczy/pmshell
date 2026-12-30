/********************************************************************

   wfnetdrive.c

   The drive letters that shared folders have already: see wfnetdrive.h.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include <windows.h>
#include <shlwapi.h>

#include "wfnetdrive.h"

#define BUFFER_CB    16384

/* The paths by letter: what is connected, and what Windows would connect at sign-in. */
static VOID
Collect(DWORD dwScope, WCHAR (*pszPaths)[NETPATH_CCH])
{
   LPNETRESOURCEW pnr = LocalAlloc(LPTR, BUFFER_CB);
   HANDLE hEnum;
   DWORD c, cb, i;

   if (pnr && WNetOpenEnumW(dwScope, RESOURCETYPE_DISK, 0, NULL, &hEnum) == NO_ERROR) {
      while (c = (DWORD)-1, cb = BUFFER_CB, WNetEnumResourceW(hEnum, &c, pnr, &cb) == NO_ERROR)
         for (i = 0; i < c; i++) {
            LPCWSTR pszLocal = pnr[i].lpLocalName;
            INT iDrive = pszLocal && pszLocal[0] && pszLocal[1] == L':' ? PathGetDriveNumberW(pszLocal) : -1;

            if (iDrive >= 0 && iDrive < NETDRIVES_MAX && pnr[i].lpRemoteName && !pszPaths[iDrive][0])
               lstrcpynW(pszPaths[iDrive], pnr[i].lpRemoteName, NETPATH_CCH);
         }
      WNetCloseEnum(hEnum);
   }
   LocalFree(pnr);
}

INT
NetDrivesLoad(NETDRIVE *pDrives, INT cMax)
{
   WCHAR (*pszPaths)[NETPATH_CCH] = LocalAlloc(LPTR, NETDRIVES_MAX * NETPATH_CCH * sizeof(WCHAR));
   DWORD dwDrives = GetLogicalDrives();
   INT i, c = 0;

   if (!pszPaths)
      return 0;
   Collect(RESOURCE_CONNECTED, pszPaths);
   Collect(RESOURCE_REMEMBERED, pszPaths);
   for (i = 0; i < NETDRIVES_MAX && c < cMax; i++) {
      if (!pszPaths[i][0])
         continue;
      pDrives[c].chDrive = (WCHAR)(L'A' + i);
      pDrives[c].bConnected = (dwDrives & (1 << i)) != 0;
      lstrcpynW(pDrives[c].szPath, pszPaths[i], NETPATH_CCH);
      c++;
   }
   LocalFree(pszPaths);
   return c;
}

WCHAR
NetDriveOf(LPCWSTR pszPath)
{
   NETDRIVE *pDrives = LocalAlloc(LPTR, NETDRIVES_MAX * sizeof(NETDRIVE));
   INT i, c = pDrives ? NetDrivesLoad(pDrives, NETDRIVES_MAX) : 0;
   WCHAR ch = 0;

   for (i = 0; i < c && !ch; i++)
      if (lstrcmpiW(pDrives[i].szPath, pszPath) == 0)
         ch = pDrives[i].chDrive;
   LocalFree(pDrives);
   return ch;
}
