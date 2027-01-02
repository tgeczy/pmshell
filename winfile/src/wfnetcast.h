/********************************************************************

   wfnetcast.h

   Asks everybody on the networks this PC is in, and takes the answers.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026-2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <winsock2.h>
#include <windows.h>

#define NETCAST_MAKE_CB    1024

/* Writes the question into pszPacket, of NETCAST_MAKE_CB. It is asked for anew each time. */
typedef VOID (*NETCASTMAKE)(LPSTR pszPacket);

/* One answer, with a zero at its end, and who sent it. Nothing in it is to be believed but that. */
typedef VOID (*NETCASTTAKE)(VOID *pv, LPCSTR pszPacket, IN_ADDR addr);

/* Asks at that port of the group 239.255.255.250, twice, as a packet may get lost, and listens for dwListen
   milliseconds. For a thread that can wait, after WSAStartup. */
VOID NetCastAsk(USHORT usPort, NETCASTMAKE pfnMake, NETCASTTAKE pfnTake, VOID *pv, DWORD dwListen);
