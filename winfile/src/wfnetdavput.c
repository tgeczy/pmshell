/********************************************************************

   wfnetdavput.c

   Uploading to WebDAV: see wfnetdavput.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetdavput.h"
#include "wfnetdav.h"
#include "wfnetftp.h"

#include <shlwapi.h>

#define ANSWER_MAX      0x100000
#define HEADERS_CCH     (NETPATH_CCH + 64)

static LONG s_nNever;                        /* to put things in order the user has not to wait */

/* ppszAnswer can be NULL, or gets what it says, for LocalFree. */
static DWORD
Ask(NETDAVPUT *pPut, LPCWSTR pszMethod, LPCWSTR pszName, HTTPGET *pGet, LPSTR *ppszAnswer)
{
   WCHAR szUrl[NETPATH_CCH];
   DWORD dwError;

   if (ppszAnswer)
      *ppszAnswer = NULL;
   if (!NetIndexBelow(pPut->szFolder, pszName, szUrl))
      return ERROR_BAD_PATHNAME;
   pGet->pszMethod = pszMethod;
   pGet->cbMax = ANSWER_MAX;
   pGet->dwScheme = pPut->dwScheme;
   dwError = NetWebAsk(pPut->pWaiter, szUrl, pGet);
   pPut->dwScheme = pGet->dwScheme;
   if (!*pszName && !dwError)
      lstrcpynW(pPut->szFolder, szUrl, COUNTOF(pPut->szFolder));     /* we may have been sent on */
   if (ppszAnswer && pGet->pb && (*ppszAnswer = LocalAlloc(LPTR, pGet->cb + 1)) != NULL)
      CopyMemory(*ppszAnswer, pGet->pb, pGet->cb);
   if (pGet->pb)
      HeapFree(GetProcessHeap(), 0, pGet->pb);
   return dwError == pGet->dwStatus && dwError >= 200 && dwError < 300 ? NO_ERROR : dwError;
}

/* Of itself only, and not of what is in it. */
static DWORD
IsThere(NETDAVPUT *pPut, LPCWSTR pszName, BOOL *pbFolder)
{
   HTTPGET get;
   LPSTR pszAnswer;
   DWORD dwError;

   ZeroMemory(&get, sizeof(get));
   NetDavAsk(&get);
   get.pszHeaders = L"Depth: 0\r\nContent-Type: application/xml; charset=\"utf-8\"\r\n";
   dwError = Ask(pPut, get.pszMethod, pszName, &get, &pszAnswer);
   if (!dwError && !pszAnswer)
      dwError = ERROR_INVALID_DATA;
   *pbFolder = !dwError && NetDavIsFolder(pszAnswer);
   LocalFree(pszAnswer);
   return dwError;
}

/* The numbers say something else here than when a file is asked for. */
static DWORD
Problem(DWORD dwError)
{
   switch (dwError) {
   case NETWEB_STATUS | 401:
   case NETWEB_STATUS | 403:
   case NETWEB_STATUS | 405:
   case NETWEB_STATUS | 501:
      return NETERROR_NOTTAKEN;
   case NETWEB_STATUS | 413:
   case NETWEB_STATUS | 507:
      return NETERROR_NOROOM;
   }
   return dwError;
}

static VOID
Delete(const NETDAVPUT *pPut, LPCWSTR pszName)
{
   NETDAVPUT put = *pPut;
   NETWAITER waiter = *pPut->pWaiter;
   HTTPGET get;

   waiter.hwnd = NULL;                       /* nobody is asked anything for it */
   waiter.pnNow = &s_nNever;
   waiter.nJob = 0;
   put.pWaiter = &waiter;
   ZeroMemory(&get, sizeof(get));
   Ask(&put, L"DELETE", pszName, &get, NULL);
}

/* bNew: nothing else has this name, so that what is there of it can go if it fails. */
static DWORD
Put(NETDAVPUT *pPut, LPCWSTR pszName, BOOL bNew, ULONGLONG cb, HTTPSOURCE pfnSource, VOID *pvSource)
{
   HTTPGET get;
   DWORD dwError;

   ZeroMemory(&get, sizeof(get));
   get.pszHeaders = L"Content-Type: application/octet-stream\r\n";
   get.pfnSource = pfnSource;
   get.pvSource = pvSource;
   get.cbSource = cb;
   dwError = Ask(pPut, L"PUT", pszName, &get, NULL);
   /* If it was not the server that said no, half a file may be there. */
   if (bNew && dwError && !(dwError & NETWEB_STATUS))
      Delete(pPut, pszName);
   return dwError;
}

static DWORD
Move(NETDAVPUT *pPut, LPCWSTR pszFrom, LPCWSTR pszTo)
{
   WCHAR szUrl[NETPATH_CCH], szHeaders[HEADERS_CCH];
   HTTPGET get;

   if (!NetIndexBelow(pPut->szFolder, pszTo, szUrl))
      return ERROR_BAD_PATHNAME;
   lstrcpynW(szHeaders, L"Destination: ", COUNTOF(szHeaders));
   StrCatBuffW(szHeaders, szUrl, COUNTOF(szHeaders));
   StrCatBuffW(szHeaders, L"\r\nOverwrite: T\r\n", COUNTOF(szHeaders));
   ZeroMemory(&get, sizeof(get));
   get.pszHeaders = szHeaders;
   return Ask(pPut, L"MOVE", pszFrom, &get, NULL);
}

DWORD
NetDavBegin(const NETWAITER *pWaiter, LPCWSTR pszFolder, NETDAVPUT *pPut)
{
   DWORD dwError;
   BOOL bFolder;

   ZeroMemory(pPut, sizeof(*pPut));
   pPut->pWaiter = pWaiter;
   lstrcpynW(pPut->szFolder, pszFolder, COUNTOF(pPut->szFolder));
   dwError = IsThere(pPut, L"", &bFolder);
   return !(dwError & NETWEB_STATUS) || dwError == (NETWEB_STATUS | 401) || dwError == (NETWEB_STATUS | 403) ? dwError :
      NETERROR_NOTDAV;
}

DWORD
NetDavFolder(NETDAVPUT *pPut, LPCWSTR pszName)
{
   WCHAR szName[NETPATH_CCH];
   HTTPGET get;
   DWORD dwError;
   BOOL bFolder;

   if (lstrlenW(pszName) + 2 > NETPATH_CCH)
      return ERROR_BAD_PATHNAME;
   /* Some servers want the slash. */
   lstrcpyW(szName, pszName);
   lstrcatW(szName, L"/");
   ZeroMemory(&get, sizeof(get));
   dwError = Ask(pPut, L"MKCOL", szName, &get, NULL);
   if ((dwError & NETWEB_STATUS) && !IsThere(pPut, pszName, &bFolder))
      return bFolder ? NO_ERROR : ERROR_ALREADY_EXISTS;
   return Problem(dwError);
}

/* A new file goes there under its name. One in place of another gets a name for the time being, and the other goes only
   when all of it is there. */
DWORD
NetDavFile(NETDAVPUT *pPut, LPCWSTR pszName, BOOL bReplace, ULONGLONG cb, HTTPSOURCE pfnSource, VOID *pvSource)
{
   WCHAR szPart[NETPATH_CCH];
   BOOL bFolder;
   DWORD dwError = IsThere(pPut, pszName, &bFolder);

   if (dwError == (NETWEB_STATUS | 404))
      return Problem(Put(pPut, pszName, TRUE, cb, pfnSource, pvSource));
   if (dwError)
      return Problem(dwError);
   /* To move a file over a folder would take all that is in the folder with it. */
   if (bFolder)
      return ERROR_ALREADY_EXISTS;
   if (!bReplace)
      return ERROR_FILE_EXISTS;

   if (lstrlenW(pszName) + 16 > NETPATH_CCH)
      return ERROR_BAD_PATHNAME;
   wnsprintfW(szPart, COUNTOF(szPart), L"%s.%08lx.tmp", pszName, GetTickCount());
   dwError = Put(pPut, szPart, TRUE, cb, pfnSource, pvSource);
   if (dwError)
      return Problem(dwError);
   dwError = Move(pPut, szPart, pszName);
   if (dwError) {
      Delete(pPut, szPart);
      /* A server that cannot move, or takes its own address for that of another: then over the old one. */
      if (dwError & NETWEB_STATUS)
         dwError = Put(pPut, pszName, FALSE, cb, pfnSource, pvSource);
   }
   return Problem(dwError);
}
