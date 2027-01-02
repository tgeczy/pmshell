/********************************************************************

   wfnetdevice.h

   Devices that are connected but have no drive letter, such as a
   telephone, a player or a notetaker, and media servers. Windows shows
   them as folders of its own beside the drives, and through those they
   are read here. What is put on them is in wfnetdeviceput.h.

   Each has an address, "device://NAME/Folder/file.txt", made of the names
   that are seen. With that the Network window goes through them like the
   folders of a server.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>
#include <shtypes.h>

#include "wfnetindex.h"
#include "wfnetwho.h"
#include "../../src/update/http.h"

#define NETDEVICES_MAX  64

typedef struct {
   BOOL bMedia;                     /* a media server, and not a device that is connected here */
   WCHAR szName[NETTITLE_CCH];
   WCHAR szUrl[NETPATH_CCH];
} NETDEVICE;

typedef struct {
   INT c;
   NETDEVICE a[NETDEVICES_MAX];
} NETDEVICES;

BOOL NetDeviceIs(LPCWSTR pszPath);

/* Looks in a thread which there are. Then uMsg is posted to hwnd with nSearch in wParam, and in lParam a parcel with
   NETDEVICES, for LocalFree. */
BOOL NetDeviceFind(HWND hwnd, UINT uMsg, WPARAM nSearch);

/* The other two are for a thread that can wait: a device may be asleep. Both return 0 or an error. */
DWORD NetDeviceList(const NETWAITER *pWaiter, LPCWSTR pszUrl, NETENTRY **ppEntries, INT *pc);
DWORD NetDeviceGet(const NETWAITER *pWaiter, LPCWSTR pszUrl, HTTPSINK pfnSink, VOID *pvSink);

/* For wfnetdeviceput.c, in a thread with COM. Windows' own number for what is at an address, for CoTaskMemFree; the folder
   read once more; and whether it has this step, as far as was seen then. */
LPITEMIDLIST NetDeviceId(const NETWAITER *pWaiter, LPCWSTR pszUrl, DWORD *pdwError);
DWORD NetDeviceReadAgain(const NETWAITER *pWaiter, LPCWSTR pszFolder);
typedef enum { NETDEVICE_HASNOT, NETDEVICE_HASFILE, NETDEVICE_HASFOLDER, NETDEVICE_UNKNOWN } NETDEVICEHAS;    /* the last: it has to be read again */
NETDEVICEHAS NetDeviceHas(LPCWSTR pszFolder, LPCWSTR pszStep);

/* After a device has come or gone. */
VOID NetDeviceForget(VOID);

/* Whether what is at a device address comes from a media server of the network, or may do so, and not from a device that is
   connected here. */
BOOL NetDeviceIsMedia(LPCWSTR pszUrl);

/* The dialog Properties of Windows. It is looked up in a thread, which posts uMsg with nJob and a parcel for
   NetDeviceShowProperties; 0 in lParam if it is not there any more. */
BOOL NetDeviceAskProperties(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszUrl);
BOOL NetDeviceShowProperties(HWND hwnd, const VOID *pv);
