/********************************************************************

   wfnetfind.c

   The computers on your own network: see wfnetfind.h.

   A question goes out on every network the PC is in. Who answers is then
   asked for its name, each in a thread of its own, so that a slow one
   holds up nobody. All of it comes from the network and is not to be
   trusted: only the address that answered is ever connected to.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

/* What takes the place of inet_ntoa and gethostbyname is not in Windows XP. */
#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include <winsock2.h>
#include <windows.h>
#include <lm.h>
#include <shlwapi.h>

#include "wfnetfind.h"
#include "../../src/parcel.h"

#define PORT_DISCOVERY  3702
#define ASK_AGAIN_MS    700      /* a packet may get lost */
#define LISTEN_MS       4000
#define NAME_MS         3000
#define NETWORKS_MAX    16
#define ANSWERS_MAX     256
#define ID_CCH          128
#define PATH_CCH        256
#define PACKET_CB       16384

typedef struct {
   HWND hwnd;
   UINT uMsg;
   WPARAM nSearch;
   LONG cBusy;                   /* threads that may still post; the last one says that it is over */
} SEARCH;

typedef struct {
   SEARCH *pSearch;
   IN_ADDR addr;
   USHORT usPort;                /* 0: it did not say where to ask */
   CHAR szPath[PATH_CCH];
   CHAR szId[ID_CCH];
} ANSWER;

/* With the prefixes Windows uses: some boxes look for "wsdp:Device" as it is, and do not answer to another one. */
static const CHAR s_szProbe[] =
   "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
   "<soap:Envelope xmlns:soap=\"http://www.w3.org/2003/05/soap-envelope\""
   " xmlns:wsa=\"http://schemas.xmlsoap.org/ws/2004/08/addressing\""
   " xmlns:wsd=\"http://schemas.xmlsoap.org/ws/2005/04/discovery\""
   " xmlns:wsdp=\"http://schemas.xmlsoap.org/ws/2006/02/devprof\"><soap:Header>"
   "<wsa:To>urn:schemas-xmlsoap-org:ws:2005:04:discovery</wsa:To>"
   "<wsa:Action>http://schemas.xmlsoap.org/ws/2005/04/discovery/Probe</wsa:Action>"
   "<wsa:MessageID>urn:uuid:%s</wsa:MessageID></soap:Header>"
   "<soap:Body><wsd:Probe><wsd:Types>wsdp:Device</wsd:Types></wsd:Probe></soap:Body></soap:Envelope>";

static const CHAR s_szGet[] =
   "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
   "<soap:Envelope xmlns:soap=\"http://www.w3.org/2003/05/soap-envelope\""
   " xmlns:wsa=\"http://schemas.xmlsoap.org/ws/2004/08/addressing\"><soap:Header>"
   "<wsa:To>%s</wsa:To><wsa:Action>http://schemas.xmlsoap.org/ws/2004/09/transfer/Get</wsa:Action>"
   "<wsa:MessageID>urn:uuid:%s</wsa:MessageID><wsa:ReplyTo><wsa:Address>"
   "http://schemas.xmlsoap.org/ws/2004/08/addressing/role/anonymous</wsa:Address></wsa:ReplyTo>"
   "</soap:Header><soap:Body/></soap:Envelope>";

/* ---- Reading the answers ---- */

/* The text of the first element of this name, whatever its prefix. NULL if there is none. */
static LPCSTR
FindElement(LPCSTR psz, LPCSTR pszName, INT *pcch)
{
   INT cchName = lstrlenA(pszName);
   LPCSTR pszStart = psz, pszEnd;

   *pcch = 0;
   while ((psz = StrStrA(psz, pszName)) != NULL) {
      if (psz > pszStart && (psz[-1] == ':' || psz[-1] == '<')) {
         LPCSTR pszText = psz + cchName;

         if (*pszText == '>' || *pszText == ' ') {
            pszText = StrChrA(pszText, '>');
            pszEnd = pszText ? StrChrA(pszText, '<') : NULL;
            if (!pszEnd)
               return NULL;
            pszText++;
            while (pszText < pszEnd && (BYTE)*pszText <= ' ')
               pszText++;
            while (pszEnd > pszText && (BYTE)pszEnd[-1] <= ' ')
               pszEnd--;
            *pcch = (INT)(pszEnd - pszText);
            return pszText;
         }
      }
      psz += cchName;
   }
   return NULL;
}

/* A name is shown and read out: nothing in it that is not one. */
static BOOL
CopyName(LPCSTR psz, INT cch, LPWSTR pszOut)
{
   WCHAR sz[NETNAME_CCH];
   INT i, c, cOut = 0;

   if (cch <= 0 || cch >= NETNAME_CCH)
      return FALSE;
   c = MultiByteToWideChar(CP_UTF8, 0, psz, cch, sz, NETNAME_CCH - 1);
   for (i = 0; i < c; i++)
      if (sz[i] >= L' ' && !StrChrW(L"\\/:*?\"<>|\x7F", sz[i]))
         pszOut[cOut++] = sz[i];
   pszOut[cOut] = L'\0';
   return cOut > 0;
}

BOOL
NetFindReadName(LPCSTR pszAnswer, NETCOMPUTER *pComputer)
{
   INT cch, cchName, i;
   LPCSTR psz = FindElement(pszAnswer, "Computer", &cch);

   if (!psz)
      return FALSE;
   for (cchName = 0; cchName < cch && psz[cchName] != '/' && psz[cchName] != '\\'; cchName++)
      ;
   if (!CopyName(psz, cchName, pComputer->szName))
      return FALSE;

   pComputer->szGroup[0] = L'\0';
   for (i = cchName; i < cch; i++)
      if (psz[i] == ':') {
         CopyName(psz + i + 1, cch - i - 1, pComputer->szGroup);
         break;
      }
   return TRUE;
}

BOOL
NetFindReadPlace(LPCSTR pszAnswer, LPCSTR pszSender, USHORT *pusPort, LPSTR pszPath, INT cchPath)
{
   INT cch, cchSender = lstrlenA(pszSender);
   LPCSTR psz = FindElement(pszAnswer, "XAddrs", &cch);
   LPCSTR pszEnd = psz ? psz + cch : NULL;

   for (; psz && psz < pszEnd; psz++) {
      DWORD dwPort = 80;
      INT i = 0;

      if (pszEnd - psz < 7 + cchSender || StrCmpNIA(psz, "http://", 7))
         continue;
      psz += 7;
      if (StrCmpNA(psz, pszSender, cchSender))
         continue;
      psz += cchSender;
      if (psz < pszEnd && *psz == ':')
         for (dwPort = 0, psz++; psz < pszEnd && *psz >= '0' && *psz <= '9' && dwPort <= 0xFFFF; psz++)
            dwPort = dwPort * 10 + (*psz - '0');
      if (psz >= pszEnd || *psz != '/' || !dwPort || dwPort > 0xFFFF)
         continue;

      while (psz < pszEnd && (BYTE)*psz > ' ' && i < cchPath - 1)
         pszPath[i++] = *psz++;
      pszPath[i] = '\0';
      *pusPort = (USHORT)dwPort;
      return psz >= pszEnd || (BYTE)*psz <= ' ';
   }
   return FALSE;
}

/* What a computer is known by, also when it is in two networks. It goes back to it as it is, so only harmless signs. */
static BOOL
ReadId(LPCSTR pszAnswer, LPSTR pszId)
{
   LPCSTR psz = StrStrA(pszAnswer, "EndpointReference");
   INT cch = 0, i;

   psz = psz ? FindElement(psz, "Address", &cch) : NULL;
   if (!psz || cch <= 0 || cch >= ID_CCH)
      return FALSE;
   for (i = 0; i < cch; i++)
      if (!IsCharAlphaNumericA(psz[i]) && !StrChrA(":-./_", psz[i]))
         return FALSE;
   lstrcpynA(pszId, psz, cch + 1);
   return TRUE;
}

/* ---- Asking ---- */

static VOID
MakeId(LPSTR pszId)
{
   GUID guid;

   ZeroMemory(&guid, sizeof(guid));
   CoCreateGuid(&guid);
   wsprintfA(pszId, "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x", guid.Data1, guid.Data2, guid.Data3,
      guid.Data4[0], guid.Data4[1], guid.Data4[2], guid.Data4[3], guid.Data4[4], guid.Data4[5], guid.Data4[6],
      guid.Data4[7]);
}

/* Nothing here waits longer than this. */
static BOOL
WaitFor(SOCKET s, BOOL bWrite, DWORD dwStart)
{
   DWORD dwGone = GetTickCount() - dwStart;
   TIMEVAL tv;
   FD_SET set, setFailed;

   if (dwGone >= NAME_MS)
      return FALSE;
   tv.tv_sec = (NAME_MS - dwGone) / 1000;
   tv.tv_usec = (NAME_MS - dwGone) % 1000 * 1000;
   set.fd_count = setFailed.fd_count = 1;
   set.fd_array[0] = setFailed.fd_array[0] = s;
   return select(0, bWrite ? NULL : &set, bWrite ? &set : NULL, &setFailed, &tv) > 0 && set.fd_count == 1;
}

static BOOL
AskName(const ANSWER *pAnswer, NETCOMPUTER *pComputer)
{
   DWORD dwStart = GetTickCount();
   LPSTR pszBuffer = LocalAlloc(LPTR, PACKET_CB);
   CHAR szId[40];
   SOCKADDR_IN sin;
   SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
   u_long ulOn = 1;
   INT cb = 0, cbBody, c;
   BOOL bFound = FALSE;

   if (pszBuffer && s != INVALID_SOCKET) {
      ZeroMemory(&sin, sizeof(sin));
      sin.sin_family = AF_INET;
      sin.sin_addr = pAnswer->addr;
      sin.sin_port = htons(pAnswer->usPort);
      ioctlsocket(s, FIONBIO, &ulOn);
      connect(s, (SOCKADDR *)&sin, sizeof(sin));
      MakeId(szId);
      cbBody = lstrlenA(s_szGet) - 4 + lstrlenA(pAnswer->szId) + lstrlenA(szId);

      /* wsprintf writes 1024 characters at most, so the two halves one after the other. */
      wsprintfA(pszBuffer, "POST %s HTTP/1.1\r\nHost: %s:%u\r\nUser-Agent: WSDAPI\r\n"
         "Content-Type: application/soap+xml\r\nContent-Length: %d\r\nConnection: close\r\n\r\n",
         pAnswer->szPath, inet_ntoa(pAnswer->addr), pAnswer->usPort, cbBody);
      wsprintfA(pszBuffer + lstrlenA(pszBuffer), s_szGet, pAnswer->szId, szId);

      if (WaitFor(s, TRUE, dwStart) && send(s, pszBuffer, lstrlenA(pszBuffer), 0) == lstrlenA(pszBuffer)) {
         while (cb < PACKET_CB - 1 && WaitFor(s, FALSE, dwStart) &&
            (c = recv(s, pszBuffer + cb, PACKET_CB - 1 - cb, 0)) > 0)
            cb += c;
         pszBuffer[cb] = '\0';
         bFound = NetFindReadName(pszBuffer, pComputer);
      }
   }

   if (s != INVALID_SOCKET)
      closesocket(s);
   LocalFree(pszBuffer);
   return bFound;
}

static VOID
Leave(SEARCH *pSearch)
{
   if (InterlockedDecrement(&pSearch->cBusy) == 0) {
      PostMessage(pSearch->hwnd, pSearch->uMsg, pSearch->nSearch, 0);
      WSACleanup();
      LocalFree(pSearch);
   }
}

static DWORD WINAPI
NameThread(LPVOID pv)
{
   ANSWER *pAnswer = pv;
   NETCOMPUTER *pComputer = LocalAlloc(LPTR, sizeof(*pComputer));
   WKSTA_INFO_100 *pInfo = NULL;
   WCHAR szServer[20];

   if (pComputer) {
      MultiByteToWideChar(CP_ACP, 0, inet_ntoa(pAnswer->addr), -1, pComputer->szAddress,
         ARRAYSIZE(pComputer->szAddress));
      if (!pAnswer->usPort || !AskName(pAnswer, pComputer)) {
         wsprintfW(szServer, L"\\\\%s", pComputer->szAddress);
         if (NetWkstaGetInfo(szServer, 100, (LPBYTE *)&pInfo) == NERR_Success && pInfo) {
            lstrcpynW(pComputer->szName, pInfo->wki100_computername, NETNAME_CCH);
            lstrcpynW(pComputer->szGroup, pInfo->wki100_langroup, NETNAME_CCH);
         }
         if (pInfo)
            NetApiBufferFree(pInfo);
         if (!pComputer->szName[0])
            lstrcpynW(pComputer->szName, pComputer->szAddress, NETNAME_CCH);
      }
      if (!Parcel_Post(pAnswer->pSearch->hwnd, pAnswer->pSearch->uMsg, pAnswer->pSearch->nSearch, pComputer))
         LocalFree(pComputer);
   }

   Leave(pAnswer->pSearch);
   LocalFree(pAnswer);
   return 0;
}

static VOID
TakeAnswer(SEARCH *pSearch, LPCSTR pszPacket, IN_ADDR addr, CHAR (*pszKnown)[ID_CCH], INT *pcKnown)
{
   ANSWER *pAnswer;
   HANDLE hThread;
   INT i;

   /* Printers and televisions answer too. */
   if (*pcKnown >= ANSWERS_MAX || !StrStrA(pszPacket, "ProbeMatch") || !StrStrA(pszPacket, ":Computer"))
      return;

   pAnswer = LocalAlloc(LPTR, sizeof(*pAnswer));
   if (!pAnswer)
      return;
   if (!ReadId(pszPacket, pAnswer->szId))
      lstrcpynA(pAnswer->szId, inet_ntoa(addr), ID_CCH);
   for (i = 0; i < *pcKnown; i++)
      if (!lstrcmpiA(pszKnown[i], pAnswer->szId)) {
         LocalFree(pAnswer);
         return;
      }
   lstrcpynA(pszKnown[(*pcKnown)++], pAnswer->szId, ID_CCH);

   pAnswer->pSearch = pSearch;
   pAnswer->addr = addr;
   if (!NetFindReadPlace(pszPacket, inet_ntoa(addr), &pAnswer->usPort, pAnswer->szPath, PATH_CCH))
      pAnswer->usPort = 0;

   InterlockedIncrement(&pSearch->cBusy);
   hThread = CreateThread(NULL, 0, NameThread, pAnswer, 0, NULL);
   if (hThread)
      CloseHandle(hThread);
   else {
      LocalFree(pAnswer);
      InterlockedDecrement(&pSearch->cBusy);
   }
}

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
SendProbe(const SOCKET *ps, INT c)
{
   CHAR szPacket[1024], szId[40];
   SOCKADDR_IN sin;
   INT i;

   ZeroMemory(&sin, sizeof(sin));
   sin.sin_family = AF_INET;
   sin.sin_addr.s_addr = inet_addr("239.255.255.250");
   sin.sin_port = htons(PORT_DISCOVERY);
   for (i = 0; i < c; i++) {
      MakeId(szId);
      wsprintfA(szPacket, s_szProbe, szId);
      sendto(ps[i], szPacket, lstrlenA(szPacket), 0, (SOCKADDR *)&sin, sizeof(sin));
   }
}

static DWORD WINAPI
SearchThread(LPVOID pv)
{
   SEARCH *pSearch = pv;
   SOCKET as[NETWORKS_MAX];
   INT c = OpenSockets(as), cKnown = 0, i;
   LPSTR pszPacket = LocalAlloc(LPTR, PACKET_CB);
   CHAR (*pszKnown)[ID_CCH] = LocalAlloc(LPTR, ANSWERS_MAX * ID_CCH);
   DWORD dwStart = GetTickCount();
   BOOL bAgain = FALSE;

   if (c && pszPacket && pszKnown) {
      SendProbe(as, c);
      while (GetTickCount() - dwStart < LISTEN_MS) {
         TIMEVAL tv = { 0, 100000 };
         FD_SET set;

         if (!bAgain && GetTickCount() - dwStart >= ASK_AGAIN_MS) {
            SendProbe(as, c);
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
               TakeAnswer(pSearch, pszPacket, sin.sin_addr, pszKnown, &cKnown);
            }
         }
      }
   }

   for (i = 0; i < c; i++)
      closesocket(as[i]);
   LocalFree(pszPacket);
   LocalFree(pszKnown);
   Leave(pSearch);
   return 0;
}

BOOL
NetFindBegin(HWND hwnd, UINT uMsg, WPARAM nSearch)
{
   SEARCH *pSearch;
   WSADATA data;
   HANDLE hThread;

   if (WSAStartup(MAKEWORD(2, 2), &data))
      return FALSE;
   pSearch = LocalAlloc(LPTR, sizeof(*pSearch));
   if (pSearch) {
      pSearch->hwnd = hwnd;
      pSearch->uMsg = uMsg;
      pSearch->nSearch = nSearch;
      pSearch->cBusy = 1;
      hThread = CreateThread(NULL, 0, SearchThread, pSearch, 0, NULL);
      if (hThread) {
         CloseHandle(hThread);
         return TRUE;
      }
      LocalFree(pSearch);
   }
   WSACleanup();
   return FALSE;
}
