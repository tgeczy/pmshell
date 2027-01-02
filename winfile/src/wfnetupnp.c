/********************************************************************

   wfnetupnp.c

   Devices for music and films on the network: see wfnetupnp.h.

   The question goes out as all such programs ask it (SSDP). Who answers
   says where its description is, and that is fetched in a thread for each.
   All of it comes from the network and is not to be trusted: only the
   address that answered is ever asked, and only a page there is opened.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

/* What takes the place of inet_ntoa is not in Windows XP. */
#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include "wfnetcast.h"
#include "winfile.h"
#include "wfnetupnp.h"
#include "wfnetfind.h"
#include "../../src/version.h"
#include "../../src/parcel.h"
#include "../../src/update/http.h"

#include <shlwapi.h>

#define PORT_SSDP       1900
#define LISTEN_MS       4000
#define ANSWERS_MAX     128
#define FROM_ONE_MAX    6              /* and from one address: a computer can be several devices */
#define DESCRIBE_MS     10000          /* a description is there by then, or not wanted */
#define TEXT_MAX        0x20000        /* a description is a few thousand signs */

static const WCHAR c_szSetting[] = L"FindMediaDevices";

typedef struct {
   HWND hwnd;
   UINT uMsg;
   WPARAM nSearch;
   LONG cBusy;
   INT cKnown;
   ULONG aulFrom[ANSWERS_MAX];
   WCHAR aszKnown[ANSWERS_MAX][NETUPNP_PAGE_CCH];     /* where descriptions are; only for the thread that listens */
} SEARCH;

typedef struct {
   SEARCH *pSearch;
   WCHAR szUrl[NETUPNP_PAGE_CCH];
} ANSWER;

BOOL
NetUpnpIsOn(VOID)
{
   return GetPrivateProfileInt(szSettings, c_szSetting, FALSE, szTheINIFile) != 0;
}

VOID
NetUpnpTurn(BOOL bOn)
{
   WritePrivateProfileString(szSettings, c_szSetting, bOn ? L"1" : L"0", szTheINIFile);
}

/* ---- Addresses ---- */

/* Only what an address may have in it, and nobody's name before the computer. */
static BOOL
IsClean(LPCSTR psz, INT cch)
{
   INT i;

   for (i = 0; i < cch; i++)
      if (!((psz[i] >= 'a' && psz[i] <= 'z') || (psz[i] >= 'A' && psz[i] <= 'Z') || (psz[i] >= '0' && psz[i] <= '9') ||
         (psz[i] && StrChrA("-._~:/?#[]!$&'()*+,;=%", psz[i]))))
         return FALSE;
   return cch > 0;
}

/* How long "http://192.168.1.7:8080" is at the beginning, if it is this computer. 0 if it is not. */
static INT
HostIn(LPCSTR psz, INT cch, LPCSTR pszSender)
{
   INT cchSender = lstrlenA(pszSender), i, nPort = 0;

   if (cch > 7 && StrCmpNIA(psz, "http://", 7) == 0)
      i = 7;
   else if (cch > 8 && StrCmpNIA(psz, "https://", 8) == 0)
      i = 8;
   else
      return 0;
   if (cch < i + cchSender || StrCmpNA(psz + i, pszSender, cchSender))
      return 0;
   i += cchSender;
   if (i < cch && psz[i] == ':') {
      for (i++; i < cch && psz[i] >= '0' && psz[i] <= '9' && nPort <= 0xFFFF; i++)
         nPort = nPort * 10 + psz[i] - '0';
      if (!nPort || nPort > 0xFFFF)
         return 0;
   }
   return i == cch || psz[i] == '/' || psz[i] == '?' ? i : 0;
}

BOOL
NetUpnpReadPlace(LPCSTR pszAnswer, LPCSTR pszSender, LPWSTR pszUrl, INT cch)
{
   LPCSTR psz = pszAnswer;
   INT i;

   /* A line of its own: "LOCATION: http://..." */
   while (psz && StrCmpNIA(psz, "LOCATION:", 9)) {
      psz = StrChrA(psz, '\n');
      if (psz)
         psz++;
   }
   if (!psz)
      return FALSE;
   for (psz += 9; *psz == ' ' || *psz == '\t'; psz++)
      ;
   for (i = 0; (BYTE)psz[i] > ' '; i++)
      ;
   if (i >= cch || !IsClean(psz, i) || !HostIn(psz, i, pszSender))
      return FALSE;
   pszUrl[MultiByteToWideChar(CP_ACP, 0, psz, i, pszUrl, cch - 1)] = CHAR_NULL;
   return TRUE;
}

/* ---- The description ---- */

/* What is written as &amp; and the like, in place. */
static VOID
Decode(LPSTR psz)
{
   static const struct { LPCSTR psz; CHAR ch; } c_a[] =
      { { "&amp;", '&' }, { "&lt;", '<' }, { "&gt;", '>' }, { "&quot;", '"' }, { "&apos;", '\'' }, { "&#39;", '\'' } };
   LPSTR pszOut = psz;
   INT i;

   while (*psz) {
      for (i = 0; i < (INT)COUNTOF(c_a) && StrCmpNIA(psz, c_a[i].psz, lstrlenA(c_a[i].psz)); i++)
         ;
      if (i < (INT)COUNTOF(c_a)) {
         *pszOut++ = c_a[i].ch;
         psz += lstrlenA(c_a[i].psz);
      }
      else
         *pszOut++ = *psz++;
   }
   *pszOut = '\0';
}

/* FALSE if there is none. One that is too long is cut. */
static BOOL
ReadText(LPCSTR pszText, LPCSTR pszElement, LPSTR pszOut, INT cch)
{
   INT cchFound;
   LPCSTR psz = NetFindElement(pszText, pszElement, &cchFound);

   pszOut[0] = '\0';
   if (!psz || cchFound <= 0)
      return FALSE;
   lstrcpynA(pszOut, psz, min(cchFound + 1, cch));
   Decode(pszOut);
   return pszOut[0] != '\0';
}

/* It is shown and read out. */
static VOID
ToName(LPCSTR psz, LPWSTR pszOut, INT cch)
{
   INT i;

   if (!MultiByteToWideChar(CP_UTF8, 0, psz, -1, pszOut, cch))
      pszOut[cch - 1] = CHAR_NULL;
   for (i = 0; pszOut[i]; i++)
      if (pszOut[i] < L' ' || pszOut[i] == 0x7F)
         pszOut[i] = L' ';
   StrTrimW(pszOut, L" ");
}

/* The page: whole, or from the computer on, or beside the description. */
static VOID
ReadPage(LPCSTR pszText, LPCWSTR pszUrl, LPWSTR pszPage)
{
   CHAR szPage[NETUPNP_PAGE_CCH], szBase[NETUPNP_PAGE_CCH], szOther[NETUPNP_PAGE_CCH], szSender[64];
   LPCSTR pszHost;
   INT i, cchHost, cchBase;

   pszPage[0] = CHAR_NULL;
   if (!ReadText(pszText, "presentationURL", szPage, sizeof(szPage)) || !IsClean(szPage, lstrlenA(szPage)) ||
      !WideCharToMultiByte(CP_ACP, 0, pszUrl, -1, szBase, sizeof(szBase), NULL, NULL))
      return;
   pszHost = StrStrA(szBase, "://");
   if (!pszHost)
      return;
   for (pszHost += 3, i = 0; i < (INT)sizeof(szSender) - 1 && pszHost[i] && pszHost[i] != ':' && pszHost[i] != '/'; i++)
      szSender[i] = pszHost[i];
   szSender[i] = '\0';
   /* It may name another place to begin from, on the same computer. */
   if (ReadText(pszText, "URLBase", szOther, sizeof(szOther)) && IsClean(szOther, lstrlenA(szOther)) &&
      HostIn(szOther, lstrlenA(szOther), szSender))
      lstrcpynA(szBase, szOther, sizeof(szBase));
   cchHost = HostIn(szBase, lstrlenA(szBase), szSender);

   if (StrStrA(szPage, "://")) {
      /* On another computer, or with a program of its own in place of http: not for us. */
      if (!HostIn(szPage, lstrlenA(szPage), szSender))
         return;
      cchBase = 0;
   }
   else if (szPage[0] == '/' && szPage[1] != '/')
      cchBase = cchHost;
   else if (szPage[0] == '/')
      return;
   else
      for (cchBase = lstrlenA(szBase); cchBase > cchHost && szBase[cchBase - 1] != '/'; cchBase--)
         ;
   szBase[cchBase] = '\0';
   if (cchBase + lstrlenA(szPage) + 2 > NETUPNP_PAGE_CCH)
      return;
   wnsprintfW(pszPage, NETUPNP_PAGE_CCH, cchBase && szBase[cchBase - 1] != '/' && szPage[0] != '/' ? L"%hs/%hs" : L"%hs%hs",
      szBase, szPage);
}

BOOL
NetUpnpReadDevice(LPCSTR pszText, LPCWSTR pszUrl, NETUPNP *pDevice)
{
   CHAR sz[NETUPNP_NAME_CCH];

   ZeroMemory(pDevice, sizeof(*pDevice));
   if (!ReadText(pszText, "friendlyName", sz, sizeof(sz)))
      return FALSE;
   ToName(sz, pDevice->szName, COUNTOF(pDevice->szName));
   if (ReadText(pszText, "UDN", sz, sizeof(sz)))
      ToName(sz, pDevice->szId, COUNTOF(pDevice->szId));
   ReadText(pszText, "deviceType", sz, sizeof(sz));
   pDevice->nKind = StrStrIA(sz, ":MediaServer:") ? UPNP_SERVER : StrStrIA(sz, ":MediaRenderer:") ? UPNP_RECEIVER :
      StrStrIA(sz, ":InternetGatewayDevice:") ? UPNP_ROUTER : UPNP_OTHER;
   ReadPage(pszText, pszUrl, pDevice->szPage);
   return pDevice->szName[0] != CHAR_NULL;
}

/* ---- Asking ---- */

typedef struct {
   DWORD dwStart;
   DWORD cb;
   CHAR sz[TEXT_MAX + 1];             /* zeros from the start */
} TEXTSINK;

/* One that sends a byte now and then would keep the thread for ever. */
static DWORD WINAPI
TakeText(VOID *pv, const BYTE *pb, DWORD cb, ULONGLONG cbAll)
{
   TEXTSINK *pText = pv;

   (VOID)cbAll;
   if (GetTickCount() - pText->dwStart > DESCRIBE_MS)
      return ERROR_TIMEOUT;
   if (cb > TEXT_MAX - pText->cb)
      return ERROR_FILE_TOO_LARGE;
   CopyMemory(pText->sz + pText->cb, pb, cb);
   pText->cb += cb;
   return NO_ERROR;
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
DescribeThread(LPVOID pv)
{
   ANSWER *pAnswer = pv;
   NETUPNP *pDevice = LocalAlloc(LPTR, sizeof(*pDevice));
   TEXTSINK *pText = LocalAlloc(LPTR, sizeof(*pText));
   HTTPGET get;

   ZeroMemory(&get, sizeof(get));
   get.pszUrl = pAnswer->szUrl;
   get.pszAgent = L"PMShell/" TEXT(VER_STRING);
   get.pszMethod = L"GET";          /* said like this, being sent on to somewhere else is not followed */
   get.pfnSink = TakeText;
   get.pvSink = pText;
   if (pText)
      pText->dwStart = GetTickCount();
   if (pDevice && pText && !Http_Get(&get) && NetUpnpReadDevice(pText->sz, pAnswer->szUrl, pDevice) &&
      Parcel_Post(pAnswer->pSearch->hwnd, pAnswer->pSearch->uMsg, pAnswer->pSearch->nSearch, pDevice))
      pDevice = NULL;
   LocalFree(pText);
   LocalFree(pDevice);
   Leave(pAnswer->pSearch);
   LocalFree(pAnswer);
   return 0;
}

static VOID
TakeAnswer(VOID *pv, LPCSTR pszPacket, IN_ADDR addr)
{
   SEARCH *pSearch = pv;
   ANSWER *pAnswer;
   HANDLE hThread;
   INT i, cFrom = 0;

   if (pSearch->cKnown >= ANSWERS_MAX || StrCmpNIA(pszPacket, "HTTP/1.1 200", 12))
      return;
   for (i = 0; i < pSearch->cKnown; i++)
      cFrom += pSearch->aulFrom[i] == addr.s_addr;
   if (cFrom >= FROM_ONE_MAX)
      return;
   pAnswer = LocalAlloc(LPTR, sizeof(*pAnswer));
   if (!pAnswer)
      return;
   pAnswer->pSearch = pSearch;
   if (!NetUpnpReadPlace(pszPacket, inet_ntoa(addr), pAnswer->szUrl, COUNTOF(pAnswer->szUrl))) {
      LocalFree(pAnswer);
      return;
   }
   for (i = 0; i < pSearch->cKnown; i++)
      if (!lstrcmpW(pSearch->aszKnown[i], pAnswer->szUrl)) {
         LocalFree(pAnswer);
         return;
      }
   pSearch->aulFrom[pSearch->cKnown] = addr.s_addr;
   lstrcpynW(pSearch->aszKnown[pSearch->cKnown++], pAnswer->szUrl, NETUPNP_PAGE_CCH);

   InterlockedIncrement(&pSearch->cBusy);
   hThread = CreateThread(NULL, 0, DescribeThread, pAnswer, 0, NULL);
   if (hThread)
      CloseHandle(hThread);
   else {
      LocalFree(pAnswer);
      InterlockedDecrement(&pSearch->cBusy);
   }
}

static VOID
MakeQuestion(LPSTR pszPacket)
{
   lstrcpynA(pszPacket, "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\n"
      "ST: upnp:rootdevice\r\n\r\n", NETCAST_MAKE_CB);
}

static DWORD WINAPI
SearchThread(LPVOID pv)
{
   SEARCH *pSearch = pv;

   NetCastAsk(PORT_SSDP, MakeQuestion, TakeAnswer, pSearch, LISTEN_MS);
   Leave(pSearch);
   return 0;
}

BOOL
NetUpnpBegin(HWND hwnd, UINT uMsg, WPARAM nSearch)
{
   SEARCH *pSearch;
   WSADATA data;
   HANDLE hThread;

   if (!NetUpnpIsOn() || WSAStartup(MAKEWORD(2, 2), &data))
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
