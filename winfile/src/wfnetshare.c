/********************************************************************

   wfnetshare.c

   The shared folders of a computer: see wfnetshare.h.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include <windows.h>
#include <lm.h>
#include <shlwapi.h>

#include "wfnetshare.h"
#include "../../src/parcel.h"

typedef struct {
   HWND hwnd;
   UINT uMsg;
   WPARAM nJob;
   BOOL bList;
   WCHAR szPath[NETPATH_CCH];
} JOB;

#define SHARES_MAX   10000       /* no more are shown, whatever a server says */

/* Where this window has gone in as a guest: that has to end before the same computer takes a name. */
static WCHAR s_szGuest[NETPATH_CCH];

static NETANSWER *
MakeAnswer(DWORD dwError, INT cShares)
{
   NETANSWER *pAnswer = LocalAlloc(LPTR, sizeof(*pAnswer) + cShares * sizeof(NETSHARE));

   if (pAnswer)
      pAnswer->dwError = dwError;
   return pAnswer;
}

static NETANSWER *
TryList(LPWSTR pszServer)
{
   SHARE_INFO_1 *pInfo = NULL;
   NETANSWER *pAnswer;
   DWORD cRead = 0, cAll = 0, i;
   DWORD dwError = NetShareEnum(pszServer, 1, (LPBYTE *)&pInfo, MAX_PREFERRED_LENGTH, &cRead, &cAll, NULL);

   if (dwError != NERR_Success || !pInfo)
      cRead = 0;
   cRead = min(cRead, SHARES_MAX);
   pAnswer = MakeAnswer(dwError, (INT)cRead);
   for (i = 0; pAnswer && i < cRead; i++) {
      NETSHARE *pShare = &pAnswer->aShares[pAnswer->cShares];
      INT cch = lstrlenW(pInfo[i].shi1_netname);

      /* Folders only, and not the hidden ones: those end with a dollar sign. */
      if ((pInfo[i].shi1_type & 0xFF) != STYPE_DISKTREE || !cch || cch >= NETSHARE_CCH ||
         pInfo[i].shi1_netname[cch - 1] == L'$')
         continue;
      lstrcpynW(pShare->szName, pInfo[i].shi1_netname, NETSHARE_CCH);
      if (pInfo[i].shi1_remark)
         lstrcpynW(pShare->szRemark, pInfo[i].shi1_remark, NETREMARK_CCH);
      pAnswer->cShares++;
   }
   if (pInfo)
      NetApiBufferFree(pInfo);
   return pAnswer;
}

static NETANSWER *
TryEnter(LPCWSTR pszPath)
{
   WIN32_FIND_DATAW wfd;
   WCHAR szAll[NETPATH_CCH + 4];
   DWORD dwError = ERROR_SUCCESS;
   HANDLE hFind;

   wnsprintfW(szAll, ARRAYSIZE(szAll), L"%s\\*", pszPath);
   hFind = FindFirstFileW(szAll, &wfd);
   if (hFind != INVALID_HANDLE_VALUE)
      FindClose(hFind);
   else {
      dwError = GetLastError();
      if (dwError == ERROR_FILE_NOT_FOUND || dwError == ERROR_NO_MORE_FILES)     /* only empty */
         dwError = ERROR_SUCCESS;
   }
   return MakeAnswer(dwError, 0);
}

static NETANSWER *
Try(JOB *pJob)
{
   return pJob->bList ? TryList(pJob->szPath) : TryEnter(pJob->szPath);
}

static BOOL
WantsName(const NETANSWER *pAnswer)
{
   if (!pAnswer)
      return FALSE;
   switch (pAnswer->dwError) {
   case ERROR_ACCESS_DENIED:
   case ERROR_INVALID_PASSWORD:
   case ERROR_LOGON_FAILURE:
   case ERROR_ACCOUNT_RESTRICTION:
   case ERROR_ACCOUNT_DISABLED:
   case ERROR_LOGON_TYPE_NOT_GRANTED:
   case ERROR_NO_SUCH_USER:
      return TRUE;
   }
   return FALSE;
}

/* "\\server\share" of a longer path; for a computer alone "\\server\IPC$", which every one has. */
static VOID
GetRoot(LPCWSTR pszPath, LPWSTR pszRoot, INT cch)
{
   LPWSTR psz;

   lstrcpynW(pszRoot, pszPath, cch);
   psz = StrChrW(pszRoot + 2, L'\\');
   if (!psz)
      StrCatBuffW(pszRoot, L"\\IPC$", cch);
   else if ((psz = StrChrW(psz + 1, L'\\')) != NULL)
      *psz = L'\0';
}

VOID
NetShareProvider(LPWSTR pszProvider, DWORD cch)
{
   if (WNetGetProviderNameW(WNNC_NET_LANMAN, pszProvider, &cch) != NO_ERROR)
      pszProvider[0] = L'\0';
}

static DWORD WINAPI
JobThread(LPVOID pv)
{
   JOB *pJob = pv;
   NETANSWER *pAnswer = Try(pJob);
   WCHAR szRoot[NETPATH_CCH + 8], szProvider[128];
   NETRESOURCEW nr;
   DWORD dwError;

   if (WantsName(pAnswer)) {
      GetRoot(pJob->szPath, szRoot, ARRAYSIZE(szRoot));
      ZeroMemory(&nr, sizeof(nr));
      nr.dwType = pJob->bList ? RESOURCETYPE_ANY : RESOURCETYPE_DISK;
      nr.lpRemoteName = szRoot;
      NetShareProvider(szProvider, ARRAYSIZE(szProvider));
      nr.lpProvider = szProvider[0] ? szProvider : NULL;

      if (s_szGuest[0]) {
         WNetCancelConnection2W(s_szGuest, 0, FALSE);
         s_szGuest[0] = L'\0';
      }
      if (WNetAddConnection2W(&nr, L"", L"Guest", 0) == NO_ERROR) {
         lstrcpynW(s_szGuest, szRoot, ARRAYSIZE(s_szGuest));
         LocalFree(pAnswer);
         pAnswer = Try(pJob);
         if (WantsName(pAnswer)) {
            WNetCancelConnection2W(s_szGuest, 0, FALSE);
            s_szGuest[0] = L'\0';
         }
      }

      /* The question of Windows itself: it asks again after a wrong password, and can keep the right one. */
      if (WantsName(pAnswer)) {
         dwError = WNetAddConnection3W(pJob->hwnd, &nr, NULL, NULL, CONNECT_INTERACTIVE | CONNECT_PROMPT);
         LocalFree(pAnswer);
         pAnswer = dwError == NO_ERROR ? Try(pJob) : MakeAnswer(dwError, 0);
      }
   }

   if (!pAnswer || !Parcel_Post(pJob->hwnd, pJob->uMsg, pJob->nJob, pAnswer))
      LocalFree(pAnswer);
   LocalFree(pJob);
   return 0;
}

static BOOL
Begin(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszPath, BOOL bList)
{
   JOB *pJob = LocalAlloc(LPTR, sizeof(*pJob));
   HANDLE hThread;

   if (!pJob)
      return FALSE;
   pJob->hwnd = hwnd;
   pJob->uMsg = uMsg;
   pJob->nJob = nJob;
   pJob->bList = bList;
   lstrcpynW(pJob->szPath, pszPath, NETPATH_CCH);
   hThread = CreateThread(NULL, 0, JobThread, pJob, 0, NULL);
   if (!hThread) {
      LocalFree(pJob);
      return FALSE;
   }
   CloseHandle(hThread);
   return TRUE;
}

BOOL
NetShareList(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszServer)
{
   return Begin(hwnd, uMsg, nJob, pszServer, TRUE);
}

BOOL
NetShareEnter(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszPath)
{
   return Begin(hwnd, uMsg, nJob, pszPath, FALSE);
}
