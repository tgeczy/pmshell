/********************************************************************

   wfnetcast.c

   Asks everybody on the network: see wfnetcast.h.

   Copyright (c) 2026-2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

/* What takes the place of inet_ntoa and gethostbyname is not in Windows XP. */
#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include "wfnetcast.h"

#define ASK_AGAIN_MS    700
#define NETWORKS_MAX    16
#define PACKET_CB       16384

/* One for each network: Windows would send it into one of them only. */
static INT
OpenSockets(SOCKET *ps)
{
   CHAR szHost[256];
   struct hostent *phe;
   SOCKADDR_IN sin;
   INT i, c = 0;

   if (gethostname(szHost, sizeof(szHost)) || (phe = gethostbyname(szHost)) == NULL || phe->h_addrtype != AF_INET)
      return 0;
   for (i = 0; phe->h_addr_list[i] && c < NETWORKS_MAX; i++) {
      ZeroMemory(&sin, sizeof(sin));
      sin.sin_family = AF_INET;
      CopyMemory(&sin.sin_addr, phe->h_addr_list[i], sizeof(sin.sin_addr));
      ps[c] = socket(AF_INET, SOCK_DGRAM, 0);
      if (ps[c] == INVALID_SOCKET)
         continue;
      /* 9 is IP_MULTICAST_IF of Winsock 2. */
      if (bind(ps[c], (SOCKADDR *)&sin, sizeof(sin)) ||
         setsockopt(ps[c], IPPROTO_IP, 9, (const CHAR *)&sin.sin_addr, sizeof(sin.sin_addr)))
         closesocket(ps[c]);
      else
         c++;
   }
   return c;
}

static VOID
Send(const SOCKET *ps, INT c, USHORT usPort, NETCASTMAKE pfnMake)
{
   CHAR szPacket[NETCAST_MAKE_CB];
   SOCKADDR_IN sin;
   INT i;

   ZeroMemory(&sin, sizeof(sin));
   sin.sin_family = AF_INET;
   sin.sin_addr.s_addr = inet_addr("239.255.255.250");
   sin.sin_port = htons(usPort);
   for (i = 0; i < c; i++) {
      pfnMake(szPacket);
      sendto(ps[i], szPacket, lstrlenA(szPacket), 0, (SOCKADDR *)&sin, sizeof(sin));
   }
}

VOID
NetCastAsk(USHORT usPort, NETCASTMAKE pfnMake, NETCASTTAKE pfnTake, VOID *pv, DWORD dwListen)
{
   SOCKET as[NETWORKS_MAX];
   INT c = OpenSockets(as), i;
   LPSTR pszPacket = LocalAlloc(LPTR, PACKET_CB);
   DWORD dwStart = GetTickCount();
   BOOL bAgain = FALSE;

   if (c && pszPacket) {
      Send(as, c, usPort, pfnMake);
      while (GetTickCount() - dwStart < dwListen) {
         TIMEVAL tv = { 0, 100000 };
         FD_SET set;

         if (!bAgain && GetTickCount() - dwStart >= ASK_AGAIN_MS) {
            Send(as, c, usPort, pfnMake);
            bAgain = TRUE;
         }
         set.fd_count = c;
         CopyMemory(set.fd_array, as, c * sizeof(as[0]));
         if (select(0, &set, NULL, NULL, &tv) <= 0)
            continue;
         for (i = 0; i < (INT)set.fd_count; i++) {
            SOCKADDR_IN sin;
            INT cbFrom = sizeof(sin);
            INT cb = recvfrom(set.fd_array[i], pszPacket, PACKET_CB - 1, 0, (SOCKADDR *)&sin, &cbFrom);

            if (cb > 0) {
               pszPacket[cb] = '\0';
               pfnTake(pv, pszPacket, sin.sin_addr);
            }
         }
      }
   }

   for (i = 0; i < c; i++)
      closesocket(as[i]);
   LocalFree(pszPacket);
}
