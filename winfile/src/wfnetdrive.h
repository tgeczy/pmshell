/********************************************************************

   wfnetdrive.h

   The drive letters that shared folders have already.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetshare.h"

#define NETDRIVES_MAX   26

typedef struct {
   WCHAR chDrive;                /* L'Z' */
   BOOL bConnected;              /* FALSE: Windows remembers it, but it is not there now */
   WCHAR szPath[NETPATH_CCH];    /* "\\server\share" */
} NETDRIVE;

/* By letter. Asks this PC only, so it does not wait for the network. */
INT NetDrivesLoad(NETDRIVE *pDrives, INT cMax);

/* The letter of a shared folder, or 0. */
WCHAR NetDriveOf(LPCWSTR pszPath);
