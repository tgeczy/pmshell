/********************************************************************

   wfnetupnp.h

   Devices for music and films on your own network, which call themselves
   DLNA or UPnP: media servers, receivers, televisions. They are only looked
   for if the user wants that, as it asks the whole network: see
   NetUpnpIsOn. Without it media servers are not shown either.

   Many have a page of their own, for their state and their settings, which
   a browser can show.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#define NETUPNP_NAME_CCH   128
#define NETUPNP_PAGE_CCH   512

typedef enum { UPNP_OTHER, UPNP_SERVER, UPNP_RECEIVER, UPNP_ROUTER } UPNPKIND;

typedef struct {
   WCHAR szName[NETUPNP_NAME_CCH];
   WCHAR szId[NETUPNP_NAME_CCH];       /* of the device, however often it answers */
   WCHAR szPage[NETUPNP_PAGE_CCH];     /* its page, or empty; always at the address that answered */
   UPNPKIND nKind;
} NETUPNP;

/* The preference. */
BOOL NetUpnpIsOn(VOID);
VOID NetUpnpTurn(BOOL bOn);

/* Looks for them, and returns at once. For each one uMsg is posted to hwnd with nSearch and a parcel with NETUPNP, for
   LocalFree, and 0 in the end. */
BOOL NetUpnpBegin(HWND hwnd, UINT uMsg, WPARAM nSearch);

/* What is in an answer and in a description, for the tests too. pszSender is the address that answered: nothing leads
   anywhere else. FALSE if it makes no sense. */
BOOL NetUpnpReadPlace(LPCSTR pszAnswer, LPCSTR pszSender, LPWSTR pszUrl, INT cch);
BOOL NetUpnpReadDevice(LPCSTR pszText, LPCWSTR pszUrl, NETUPNP *pDevice);
