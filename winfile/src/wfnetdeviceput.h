/********************************************************************

   wfnetdeviceput.h

   Files and folders of this PC onto a device without a drive letter, for
   wfnetsend.c. Windows does the copying, as it does for Explorer: only
   it knows how each device wants it. That is for Windows Vista and later.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetprogress.h"
#include "wfnetwho.h"

typedef struct NETDEVICEPUT NETDEVICEPUT;

/* Whether this Windows can do it at all. */
BOOL NetDevicePutIs(VOID);

/* All of them for one thread, which waits. Names are as in NETTREE: "Songs/One/a.mp3", below the folder it began with.
   They return 0 or an error. */
DWORD NetDevicePutBegin(const NETWAITER *pWaiter, LPCWSTR pszFolder, NETDEVICEPUT **ppPut);

/* One that is there already is as good. */
DWORD NetDevicePutFolder(NETDEVICEPUT *pPut, LPCWSTR pszName);

/* pWork is told how far it is, and can hold it up or end it. */
DWORD NetDevicePutFile(NETDEVICEPUT *pPut, LPCWSTR pszName, LPCWSTR pszPath, BOOL bReplace, ULONGLONG cb,
   NETPROGRESS *pWork);
VOID NetDevicePutEnd(NETDEVICEPUT *pPut);
