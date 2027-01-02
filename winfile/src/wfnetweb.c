/********************************************************************

   wfnetweb.c

   Folders on a web or FTP server: see wfnetweb.h.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetweb.h"
#include "wfnetftp.h"
#include "wfnetdav.h"
#include "wfnetdevice.h"
#include "wfnetdavput.h"
#include "../../src/version.h"
#include "../../src/update/http.h"
#include "../../src/apps/frontpass.h"
#include "../../src/parcel.h"

#include <shlwapi.h>

#define PAGE_MAX        (8 * 1024 * 1024)
#define STEPS_MAX       12                /* sent on, or asked again */
#define E_NOTALIST      0x20010000
#define E_WEB_FIRST     12000             /* the errors of WinHTTP */
#define E_WEB_LAST      12999

typedef struct {
   NETWAITER waiter;
   UINT uMsg;
   WCHAR szUrl[NETPATH_CCH];
} JOB;

static volatile LONG s_nWanted;
static WCHAR s_szDav[NETPATH_CCH];        /* from here on down it is WebDAV; only for the thread that is wanted */

BOOL
NetWebIs(LPCWSTR pszPath)
{
   return StrCmpNIW(pszPath, L"https://", 8) == 0 || StrCmpNIW(pszPath, L"http://", 7) == 0 ||
      NetFtpIs(pszPath) || NetDeviceIs(pszPath);
}

/* ---- Getting a page or a file ---- */

/* Sent on to another address. Never from a secure one to one that is not, and a question that changes something goes only
   where it was meant to go. */
static BOOL
MayGoOn(const HTTPGET *pGet, LPCWSTR pszFrom, LPCWSTR pszTo)
{
   return NetWebIs(pszTo) && !NetFtpIs(pszTo) && !NetDeviceIs(pszTo) &&
      (!pGet->pszMethod || lstrcmpW(pGet->pszMethod, L"PROPFIND") == 0) &&
      (StrCmpNIW(pszFrom, L"https://", 8) != 0 || StrCmpNIW(pszTo, L"https://", 8) == 0);
}

DWORD
NetWebAsk(const NETWAITER *pWaiter, LPWSTR pszUrl, HTTPGET *pGet)
{
   WCHAR szEnd[NETPATH_CCH], szAsked[NETPATH_CCH], szOrigin[NETORIGIN_CCH], szFirst[NETORIGIN_CCH], szConfirm[NETORIGIN_CCH] = L"";
   NETWHO who;
   DWORD dwError = ERROR_CANCELLED;
   BOOL bKnown;
   INT i;

   ZeroMemory(&who, sizeof(who));
   pGet->pszUrl = pszUrl;
   pGet->pszAgent = L"PMShell/" TEXT(VER_STRING);
   pGet->pszEnd = szEnd;
   pGet->cchEnd = COUNTOF(szEnd);
   NetWhoOrigin(pszUrl, szFirst);
   for (i = 0; i < STEPS_MAX && NetWaits(pWaiter); i++) {
      NetWhoOrigin(pszUrl, szOrigin);
      if (lstrcmpW(szOrigin, szFirst))
         pGet->dwScheme = 0;              /* that was how the other server wanted it */
      bKnown = NetWhoKnown(szOrigin, &who);
      pGet->pszUser = bKnown ? who.szUser : NULL;
      pGet->pszPassword = bKnown ? who.szPassword : NULL;
      szEnd[0] = CHAR_NULL;
      lstrcpynW(szAsked, pszUrl, COUNTOF(szAsked));
      dwError = Http_Get(pGet);

      if (szEnd[0])
         lstrcpynW(pszUrl, szEnd, NETPATH_CCH);
      if (dwError >= 300 && dwError < 400 && MayGoOn(pGet, szAsked, szEnd))
         continue;
      if (szConfirm[0] && bKnown) {
         NetWhoConfirm(szConfirm, &who, dwError != 401);
         szConfirm[0] = CHAR_NULL;
      }
      if (dwError != 401 || !pWaiter->hwnd || !NetWaits(pWaiter))
         break;

      /* Sent on to a server that already knows us. */
      NetWhoOrigin(pszUrl, szOrigin);
      if (!bKnown && NetWhoKnown(szOrigin, &who))
         continue;
      dwError = NetWhoAsk(pWaiter->hwnd, szOrigin, bKnown, StrCmpNIW(szOrigin, L"https://", 8) == 0);
      if (dwError != NO_ERROR)
         break;
      lstrcpynW(szConfirm, szOrigin, COUNTOF(szConfirm));
   }
   pGet->pszUser = pGet->pszPassword = NULL;
   NetWhoWipe(&who);
   return dwError == pGet->dwStatus && dwError >= 300 && dwError < 600 ? NETWEB_STATUS | dwError : dwError;
}

DWORD
NetWebGet(const NETWAITER *pWaiter, LPCWSTR pszUrl, HTTPSINK pfnSink, VOID *pvSink)
{
   WCHAR szUrl[NETPATH_CCH];
   HTTPGET get;

   if (NetFtpIs(pszUrl))
      return NetFtpGet(pWaiter, pszUrl, pfnSink, pvSink);
   if (NetDeviceIs(pszUrl))
      return NetDeviceGet(pWaiter, pszUrl, pfnSink, pvSink);
   lstrcpynW(szUrl, pszUrl, COUNTOF(szUrl));
   ZeroMemory(&get, sizeof(get));
   get.pfnSink = pfnSink;
   get.pvSink = pvSink;
   return NetWebAsk(pWaiter, szUrl, &get);
}

static VOID
ReadList(const NETWAITER *pWaiter, NETPAGE *pPage, BOOL bDav)
{
   HTTPGET get;
   LPSTR pszPage;
   BOOL bList;

   ZeroMemory(&get, sizeof(get));
   get.cbMax = PAGE_MAX;
   if (bDav)
      NetDavAsk(&get);
   pPage->dwError = NetWebAsk(pWaiter, pPage->szUrl, &get);
   if (!pPage->dwError) {
      pszPage = LocalAlloc(LPTR, get.cb + 1);
      if (pszPage) {
         CopyMemory(pszPage, get.pb, get.cb);
         if (bDav && pPage->szUrl[lstrlenW(pPage->szUrl) - 1] != L'/')
            StrCatBuffW(pPage->szUrl, L"/", COUNTOF(pPage->szUrl));
         pPage->pEntries = bDav ? NetDavRead(pszPage, pPage->szUrl, &pPage->cEntries, &bList) :
            NetIndexRead(pszPage, pPage->szUrl, &pPage->cEntries, &bList);
         if (!bList)
            pPage->dwError = E_NOTALIST;
         LocalFree(pszPage);
      }
      else
         pPage->dwError = ERROR_NOT_ENOUGH_MEMORY;
   }
   if (get.pb)
      HeapFree(GetProcessHeap(), 0, get.pb);
}

/* As a page first: every web server knows that question, and some take the one of WebDAV for an attack. */
static VOID
ReadPage(const NETWAITER *pWaiter, NETPAGE *pPage)
{
   WCHAR szUrl[NETPATH_CCH];
   DWORD dwError;

   if (s_szDav[0] && StrCmpNW(pPage->szUrl, s_szDav, lstrlenW(s_szDav)) == 0) {
      ReadList(pWaiter, pPage, TRUE);
      return;
   }
   ReadList(pWaiter, pPage, FALSE);
   dwError = pPage->dwError;
   if ((dwError != E_NOTALIST && (dwError < (NETWEB_STATUS | 400) || dwError > (NETWEB_STATUS | 599) ||
      dwError == (NETWEB_STATUS | 401))) || !NetWaits(pWaiter))
      return;
   lstrcpynW(szUrl, pPage->szUrl, COUNTOF(szUrl));
   ReadList(pWaiter, pPage, TRUE);
   if (!pPage->dwError)
      lstrcpynW(s_szDav, pPage->szUrl, COUNTOF(s_szDav));
   else if (pPage->dwError != ERROR_CANCELLED && pPage->dwError != (NETWEB_STATUS | 401)) {
      pPage->dwError = dwError;        /* no WebDAV either: then what it said first */
      lstrcpynW(pPage->szUrl, szUrl, COUNTOF(pPage->szUrl));
   }
}

VOID
NetWebRead(const NETWAITER *pWaiter, NETPAGE *pPage)
{
   if (NetFtpIs(pPage->szUrl))
      pPage->dwError = NetFtpList(pWaiter, pPage->szUrl, &pPage->pEntries, &pPage->cEntries);
   else if (NetDeviceIs(pPage->szUrl))
      pPage->dwError = NetDeviceList(pWaiter, pPage->szUrl, &pPage->pEntries, &pPage->cEntries);
   else
      ReadPage(pWaiter, pPage);
}

BOOL
NetWebIsRefused(DWORD dwError)
{
   return dwError == E_NOTALIST || NetFtpIsRefused(dwError) ||
      (dwError >= (NETWEB_STATUS | 400) && dwError <= (NETWEB_STATUS | 599) && dwError != (NETWEB_STATUS | 401));
}

static DWORD WINAPI
JobThread(LPVOID pv)
{
   JOB *pJob = pv;
   NETPAGE *pPage = LocalAlloc(LPTR, sizeof(*pPage));

   if (pPage) {
      lstrcpynW(pPage->szUrl, pJob->szUrl, COUNTOF(pPage->szUrl));
      NetWebRead(&pJob->waiter, pPage);
      if (!Parcel_Post(pJob->waiter.hwnd, pJob->uMsg, (WPARAM)pJob->waiter.nJob, pPage))
         NetWebFree(pPage);
   }
   LocalFree(pJob);
   return 0;
}

VOID
NetWebFree(NETPAGE *pPage)
{
   LocalFree(pPage->pEntries);
   LocalFree(pPage);
}

VOID
NetWebForget(VOID)
{
   InterlockedExchange(&s_nWanted, 0);
}

BOOL
NetWebList(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszUrl)
{
   JOB *pJob = LocalAlloc(LPTR, sizeof(*pJob));
   HANDLE hThread;

   if (!pJob)
      return FALSE;
   pJob->waiter.hwnd = hwnd;
   pJob->waiter.pnNow = &s_nWanted;
   pJob->waiter.nJob = (LONG)nJob;
   pJob->uMsg = uMsg;
   lstrcpynW(pJob->szUrl, pszUrl, COUNTOF(pJob->szUrl));
   InterlockedExchange(&s_nWanted, (LONG)nJob);
   hThread = CreateThread(NULL, 0, JobThread, pJob, 0, NULL);
   if (!hThread) {
      LocalFree(pJob);
      return FALSE;
   }
   CloseHandle(hThread);
   return TRUE;
}

BOOL
NetWebError(DWORD dwError, LPWSTR pszText, INT cch)
{
   WCHAR szFormat[256];
   UINT ids = IDS_NET_HTTPERROR;
   HMODULE hModule = GetModuleHandleW(L"winhttp.dll");

   if (NetFtpError(dwError, pszText, cch))
      return TRUE;
   if (dwError >= E_WEB_FIRST && dwError <= E_WEB_LAST)
      return FormatMessage(FORMAT_MESSAGE_FROM_HMODULE | FORMAT_MESSAGE_IGNORE_INSERTS,
         hModule ? hModule : GetModuleHandleW(L"wininet.dll"), dwError, 0, pszText, cch, NULL) != 0;
   if (dwError == E_NOTALIST)
      ids = IDS_NET_NOTALIST;
   else if (dwError == NETERROR_NOTDAV)
      ids = IDS_NET_NOTDAV;
   else if (!(dwError & NETWEB_STATUS))
      return FALSE;
   else if ((dwError & 0xFFFF) == 404)
      ids = IDS_NET_NOPAGE;
   else if ((dwError & 0xFFFF) == 401 || (dwError & 0xFFFF) == 403)
      ids = IDS_NET_NOTALLOWED;

   if (!LoadString(hAppInstance, ids, szFormat, COUNTOF(szFormat)))
      return FALSE;
   wnsprintfW(pszText, cch, szFormat, dwError & 0xFFFF);
   return TRUE;
}

/* ---- Opening a file ---- */

BOOL
NetWebOnlySaves(LPCWSTR pszUrl)
{
   WCHAR szOrigin[NETORIGIN_CCH];
   NETWHO who;
   BOOL bKnown;

   NetWhoOrigin(pszUrl, szOrigin);
   bKnown = NetWhoKnown(szOrigin, &who);
   NetWhoWipe(&who);
   return bKnown || NetFtpIs(pszUrl) || NetDeviceIs(pszUrl);
}

BOOL
NetWebIsPlayed(LPCWSTR pszUrl)
{
   static const WCHAR szTypes[] = L".mp3.ogg.oga.opus.flac.wav.m4a.m4b.aac.ac3.wma.aif.aiff.ape.mka.mid.midi.spx.mod.xm"
      L".it.s3m.m3u.m3u8.pls.asx.mp4.m4v.mkv.avi.webm.ogv.mov.wmv.mpg.mpeg.ts.";
   WCHAR szType[12];
   LPCWSTR psz = StrRChrW(pszUrl, NULL, L'.');

   if (!psz || lstrlenW(psz) > 8)
      return FALSE;
   wnsprintfW(szType, COUNTOF(szType), L"%s.", psz);
   return StrStrIW(szTypes, szType) != NULL;
}

/* The program itself, and not one that only asks which program it shall be. Apps of the Store have none. */
static BOOL
PlayIt(LPCWSTR pszUrl)
{
   WCHAR szExe[MAX_PATH], szCommand[MAX_PATH + NETPATH_CCH + 8];
   DWORD cch = COUNTOF(szExe);
   STARTUPINFO si;
   PROCESS_INFORMATION pi;

   if (StrChrW(pszUrl, L'"') || FAILED(AssocQueryStringW(0, ASSOCSTR_EXECUTABLE, StrRChrW(pszUrl, NULL, L'.'), L"open", szExe, &cch)) ||
      !PathFileExistsW(szExe) || lstrcmpiW(PathFindFileNameW(szExe), L"OpenWith.exe") == 0 ||
      lstrcmpiW(PathFindFileNameW(szExe), L"rundll32.exe") == 0)
      return FALSE;

   /* No address has a quotation mark in it: see WriteLink in wfnetindex.c. */
   lstrcpynW(szCommand, L"\"", COUNTOF(szCommand));
   StrCatBuffW(szCommand, szExe, COUNTOF(szCommand));
   StrCatBuffW(szCommand, L"\" \"", COUNTOF(szCommand));
   StrCatBuffW(szCommand, pszUrl, COUNTOF(szCommand));
   StrCatBuffW(szCommand, L"\"", COUNTOF(szCommand));
   ZeroMemory(&si, sizeof(si));
   si.cb = sizeof(si);
   if (!CreateProcess(szExe, szCommand, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
      return FALSE;
   CloseHandle(pi.hThread);
   CloseHandle(pi.hProcess);
   return TRUE;
}

BOOL
NetWebOpen(HWND hwnd, LPCWSTR pszUrl)
{
   if (!NetWebIs(pszUrl) || NetFtpIs(pszUrl) || NetDeviceIs(pszUrl))
      return FALSE;
   FrontPass_Give();
   return (NetWebIsPlayed(pszUrl) && PlayIt(pszUrl)) ||
      (INT_PTR)ShellExecuteW(hwnd, NULL, pszUrl, NULL, NULL, SW_SHOWNORMAL) > 32;
}

BOOL
NetWebOpenPage(HWND hwnd, LPCWSTR pszUrl)
{
   if (StrCmpNIW(pszUrl, L"http://", 7) && StrCmpNIW(pszUrl, L"https://", 8))
      return FALSE;
   FrontPass_Give();
   return (INT_PTR)ShellExecuteW(hwnd, NULL, pszUrl, NULL, NULL, SW_SHOWNORMAL) > 32;
}
