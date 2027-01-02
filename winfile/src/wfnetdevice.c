/********************************************************************

   wfnetdevice.c

   Devices without a drive letter: see wfnetdevice.h.

   What was read last is kept, as Windows' own numbers for it (item ids):
   a folder with a hundred files would otherwise be read a hundred times
   to copy them. Only ids are kept and go from thread to thread, never
   an object of the shell.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#define COBJMACROS

#include "winfile.h"
#include "wfnetdevice.h"
#include "../../src/parcel.h"

#include <shlobj.h>
#include <shlwapi.h>

#define SCHEME          L"device://"
#define SCHEME_CCH      9
#define KEPT_MAX        6
#define PIECE_CB        0x10000
#define LOOKUPS         0x8000         /* more than twice NETENTRIES_MAX would need is not worth the room */
#define DEPTH_MAX       64

typedef struct {
   LPITEMIDLIST pidl;                  /* in its folder */
   LPWSTR pszStep;                     /* its step of the address, without the slash */
   BOOL bFolder;
   BOOL bMedia;                        /* of the root: a media server */
} CHILD;

typedef struct {
   WCHAR szUrl[NETPATH_CCH];
   LPITEMIDLIST pidl;                  /* from the desktop on */
   CHILD *pChildren;
   INT c;
} KEPT;

static KEPT s_aKept[KEPT_MAX];
static INT s_iOldest;
static HANDLE volatile s_hKept;        /* who has it may use the two above */

static const SHCOLUMNID c_idSize = { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 12 };
static const SHCOLUMNID c_idDate = { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 14 };
static const SHCOLUMNID c_idEnding = { { 0xE4F10A3C, 0x49E6, 0x405D, { 0x82, 0x88, 0xA2, 0x3B, 0xD4, 0xEE, 0xAA, 0x6C } }, 100 };

BOOL
NetDeviceIs(LPCWSTR pszPath)
{
   return StrCmpNIW(pszPath, SCHEME, SCHEME_CCH) == 0;
}

static DWORD
ErrorOf(HRESULT hr)
{
   if (SUCCEEDED(hr))
      return NO_ERROR;
   return HRESULT_FACILITY(hr) == FACILITY_WIN32 && HRESULT_CODE(hr) ? HRESULT_CODE(hr) : ERROR_GEN_FAILURE;
}

/* ---- What is kept ---- */

static BOOL
Lock(VOID)
{
   if (!s_hKept) {
      HANDLE h = CreateMutex(NULL, FALSE, NULL);

      if (h && InterlockedCompareExchangePointer((PVOID volatile *)&s_hKept, h, NULL))
         CloseHandle(h);
   }
   if (!s_hKept)
      return FALSE;
   /* With WAIT_ABANDONED it is ours as well. */
   return WaitForSingleObject(s_hKept, INFINITE) != WAIT_FAILED;
}

static VOID
Unlock(VOID)
{
   ReleaseMutex(s_hKept);
}

static VOID
FreeKept(KEPT *pKept)
{
   INT i;

   for (i = 0; i < pKept->c; i++) {
      CoTaskMemFree(pKept->pChildren[i].pidl);
      LocalFree(pKept->pChildren[i].pszStep);
   }
   LocalFree(pKept->pChildren);
   CoTaskMemFree(pKept->pidl);
   ZeroMemory(pKept, sizeof(*pKept));
}

/* Takes what is in it. */
static VOID
Keep(KEPT *pNew)
{
   INT i;

   if (!Lock()) {
      FreeKept(pNew);
      return;
   }
   for (i = 0; i < KEPT_MAX && lstrcmpW(s_aKept[i].szUrl, pNew->szUrl); i++)
      ;
   if (i == KEPT_MAX) {
      /* The devices themselves stay: see NetDeviceIsMedia. */
      if (!lstrcmpW(s_aKept[s_iOldest].szUrl, SCHEME))
         s_iOldest = (s_iOldest + 1) % KEPT_MAX;
      i = s_iOldest;
      s_iOldest = (s_iOldest + 1) % KEPT_MAX;
   }
   FreeKept(&s_aKept[i]);
   s_aKept[i] = *pNew;
   Unlock();
   ZeroMemory(pNew, sizeof(*pNew));
}

/* The id of this step in a folder that is kept, from the desktop on, for CoTaskMemFree. NULL if it is not. */
static LPITEMIDLIST
FindKept(LPCWSTR pszFolder, LPCWSTR pszStep)
{
   LPITEMIDLIST pidl = NULL;
   INT i, j;

   if (!Lock())
      return NULL;
   for (i = 0; i < KEPT_MAX; i++) {
      const KEPT *pKept = &s_aKept[i];

      if (!pKept->pidl || lstrcmpW(pKept->szUrl, pszFolder))
         continue;
      for (j = 0; j < pKept->c && !pidl; j++)
         if (lstrcmpW(pKept->pChildren[j].pszStep, pszStep) == 0)
            pidl = ILCombine(pKept->pidl, pKept->pChildren[j].pidl);
   }
   Unlock();
   return pidl;
}

/* All but the devices themselves. Windows gives other ids when one is connected again. */
VOID
NetDeviceForget(VOID)
{
   INT i;

   if (!Lock())
      return;
   for (i = 0; i < KEPT_MAX; i++)
      if (lstrcmpW(s_aKept[i].szUrl, SCHEME))
         FreeKept(&s_aKept[i]);
   Unlock();
}

/* ---- Reading a folder ---- */

static BOOL
BindFolder(LPCITEMIDLIST pidl, IShellFolder **ppFolder)
{
   IShellFolder *pDesktop;
   HRESULT hr;

   *ppFolder = NULL;
   if (FAILED(SHGetDesktopFolder(&pDesktop)))
      return FALSE;
   hr = IShellFolder_BindToObject(pDesktop, pidl, NULL, &IID_IShellFolder, (VOID **)ppFolder);
   IShellFolder_Release(pDesktop);
   return SUCCEEDED(hr) && *ppFolder;
}

static BOOL
NameOf(IShellFolder *pFolder, LPCITEMIDLIST pidl, DWORD dwHow, LPWSTR psz, INT cch)
{
   STRRET str;

   psz[0] = CHAR_NULL;
   return SUCCEEDED(IShellFolder_GetDisplayNameOf(pFolder, pidl, dwHow, &str)) &&
      SUCCEEDED(StrRetToBufW(&str, pidl, psz, cch)) && psz[0];
}

/* As the user sees it, but always with its ending: Explorer may be told to hide those. */
static BOOL
ReadName(IShellFolder *pFolder, IShellFolder2 *pDetails, LPCITEMIDLIST pidl, BOOL bFolder, LPWSTR psz, INT cch)
{
   VARIANT var;
   INT i, cchEnding, cchName;

   if (!NameOf(pFolder, pidl, SHGDN_INFOLDER, psz, cch))
      return FALSE;
   VariantInit(&var);
   if (!bFolder && pDetails && SUCCEEDED(IShellFolder2_GetDetailsEx(pDetails, pidl, &c_idEnding, &var)) &&
      var.vt == VT_BSTR && var.bstrVal && var.bstrVal[0] == L'.') {
      cchEnding = lstrlenW(var.bstrVal);
      cchName = lstrlenW(psz);
      if (cchEnding < 32 && (cchName < cchEnding || lstrcmpiW(psz + cchName - cchEnding, var.bstrVal)))
         StrCatBuffW(psz, var.bstrVal, cch);
   }
   VariantClear(&var);

   /* It is a step of an address, and is read out. */
   for (i = 0; psz[i]; i++)
      if (psz[i] < L' ' || psz[i] == L'/' || psz[i] == L'\\' || psz[i] == 0x7F)
         psz[i] = L'_';
   return lstrcmpW(psz, L".") && lstrcmpW(psz, L"..");
}

static VOID
ReadDetails(IShellFolder2 *pDetails, LPCITEMIDLIST pidl, NETENTRY *pEntry)
{
   LONGLONG cb = -1;
   FILETIME ft = { 0, 0 };
   SYSTEMTIME st;
   VARIANT var;

   if (!pDetails)
      return;
   VariantInit(&var);
   if (!pEntry->bFolder && SUCCEEDED(IShellFolder2_GetDetailsEx(pDetails, pidl, &c_idSize, &var)) && var.vt == VT_UI8 &&
      var.ullVal <= MAXLONGLONG)
      cb = (LONGLONG)var.ullVal;
   VariantClear(&var);
   if (SUCCEEDED(IShellFolder2_GetDetailsEx(pDetails, pidl, &c_idDate, &var)) && var.vt == VT_DATE &&
      VariantTimeToSystemTime(var.date, &st))
      SystemTimeToFileTime(&st, &ft);
   VariantClear(&var);
   NetIndexAbout(pEntry, cb, &ft);
}

/* Which of the folders beside the drives are devices. The others are the Control Panel of older Windows, and the like. */
static BOOL
IsDevice(IShellFolder *pFolder, LPCITEMIDLIST pidl, BOOL *pbMedia)
{
   WCHAR sz[NETPATH_CCH];
   LPCWSTR psz;

   if (!NameOf(pFolder, pidl, SHGDN_FORPARSING, sz, COUNTOF(sz)))
      return FALSE;
   psz = StrStrW(sz, L"}\\");
   *pbMedia = psz && StrCmpNIW(psz + 2, L"uuid:", 5) == 0;
   return *pbMedia || (psz && StrCmpNW(psz + 2, L"\\\\?\\", 4) == 0);
}

/* Two songs may have one name on a media server: the second is "Song (2).mp3". pnUsed finds them by a number of the name. */
static BOOL
StepFor(KEPT *pKept, WORD *pnUsed, LPWSTR pszName, INT cchName, LPWSTR pszUrl)
{
   WCHAR szFirst[NETTITLE_CCH], szEnding[32] = L"", szUrl[NETPATH_CCH];
   CHAR szUtf8[NETTITLE_CCH * 3];
   LPCWSTR pszStep;
   DWORD dwHash, n;
   INT i;

   lstrcpynW(szFirst, pszName, COUNTOF(szFirst));
   if (lstrlenW(PathFindExtensionW(szFirst)) < COUNTOF(szEnding)) {
      lstrcpynW(szEnding, PathFindExtensionW(szFirst), COUNTOF(szEnding));
      *PathFindExtensionW(szFirst) = CHAR_NULL;
   }
   for (n = 1; n < 1000; n++) {
      if (n > 1)
         wnsprintfW(pszName, cchName, L"%.200s (%lu)%s", szFirst, n, szEnding);
      if (!WideCharToMultiByte(CP_UTF8, 0, pszName, -1, szUtf8, sizeof(szUtf8), NULL, NULL) ||
         !NetIndexAddress(pKept->szUrl, szUtf8, szUrl) || lstrlenW(szUrl) + 2 > NETPATH_CCH)
         return FALSE;
      pszStep = szUrl + lstrlenW(pKept->szUrl);
      for (dwHash = 5381, i = 0; pszStep[i]; i++)
         dwHash = dwHash * 33 + pszStep[i];
      dwHash %= LOOKUPS;
      while (pnUsed[dwHash] && lstrcmpW(pKept->pChildren[pnUsed[dwHash] - 1].pszStep, pszStep))
         dwHash = (dwHash + 1) % LOOKUPS;
      if (pnUsed[dwHash])
         continue;
      pKept->pChildren[pKept->c].pszStep = StrDupW(pszStep);
      if (!pKept->pChildren[pKept->c].pszStep)
         return FALSE;
      pnUsed[dwHash] = (WORD)(pKept->c + 1);
      lstrcpynW(pszUrl, szUrl, NETPATH_CCH);
      return TRUE;
   }
   return FALSE;
}

static LPITEMIDLIST Find(const NETWAITER *pWaiter, LPCWSTR pszUrl, INT nDepth, DWORD *pdwError);

/* Reads it, and keeps the ids. ppEntries can be NULL; with pDevices only the devices are wanted, of the root. */
static DWORD
ReadFolder(const NETWAITER *pWaiter, LPCWSTR pszUrl, INT nDepth, NETENTRY **ppEntries, INT *pc, NETDEVICES *pDevices)
{
   BOOL bRoot = lstrlenW(pszUrl) == SCHEME_CCH;
   WORD *pnUsed = LocalAlloc(LPTR, LOOKUPS * sizeof(WORD));
   NETENTRY *pEntries = NULL, entry;
   IShellFolder *pFolder = NULL;
   IShellFolder2 *pDetails = NULL;
   IEnumIDList *pEnum = NULL;
   LPITEMIDLIST pidl;
   DWORD dwError = NO_ERROR;
   INT cRoom = 0, cSeen = 0;
   KEPT kept;
   HRESULT hr;

   ZeroMemory(&kept, sizeof(kept));
   lstrcpynW(kept.szUrl, pszUrl, COUNTOF(kept.szUrl));
   if (bRoot)
      dwError = ErrorOf(SHGetSpecialFolderLocation(NULL, CSIDL_DRIVES, &kept.pidl));
   else
      kept.pidl = Find(pWaiter, pszUrl, nDepth, &dwError);
   if (!dwError && !pnUsed)
      dwError = ERROR_NOT_ENOUGH_MEMORY;
   if (!dwError && !BindFolder(kept.pidl, &pFolder))
      dwError = ERROR_PATH_NOT_FOUND;
   if (!dwError) {
      hr = IShellFolder_EnumObjects(pFolder, NULL, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, &pEnum);
      if (FAILED(hr))
         dwError = ErrorOf(hr);
      else if (hr != S_OK)
         pEnum = NULL;                 /* nothing in it */
      if (FAILED(IShellFolder_QueryInterface(pFolder, &IID_IShellFolder2, (VOID **)&pDetails)))
         pDetails = NULL;
   }

   while (!dwError && pEnum) {
      SFGAOF fAttributes = SFGAO_FOLDER | SFGAO_STREAM | SFGAO_FILESYSTEM;
      BOOL bMedia = FALSE;

      /* If the device is gone in the middle, a part of the folder is not the folder. */
      hr = IEnumIDList_Next(pEnum, 1, &pidl, NULL);
      if (FAILED(hr))
         dwError = ErrorOf(hr);
      if (hr != S_OK)
         break;
      ZeroMemory(&entry, sizeof(entry));
      if (FAILED(IShellFolder_GetAttributesOf(pFolder, 1, (LPCITEMIDLIST *)&pidl, &fAttributes)))
         fAttributes = 0;
      entry.bFolder = (fAttributes & SFGAO_FOLDER) && !(fAttributes & SFGAO_STREAM);      /* an archive is a file */
      if (!NetWaits(pWaiter))
         dwError = ERROR_CANCELLED;
      else if (++cSeen > NETENTRIES_MAX)
         dwError = ERROR_IMPLEMENTATION_LIMIT;      /* also if it only tells names that cannot be used */
      else if (bRoot && ((fAttributes & SFGAO_FILESYSTEM) || !entry.bFolder || !IsDevice(pFolder, pidl, &bMedia)))
         ;
      else if (kept.c >= NETENTRIES_MAX)
         dwError = ERROR_IMPLEMENTATION_LIMIT;
      else if (!NetIndexRoom(&pEntries, kept.c, &cRoom))
         dwError = ERROR_NOT_ENOUGH_MEMORY;
      else if (ReadName(pFolder, pDetails, pidl, entry.bFolder, entry.szName, COUNTOF(entry.szName))) {
         CHILD *pNew = kept.pChildren ?
            LocalReAlloc(kept.pChildren, cRoom * sizeof(CHILD), LMEM_MOVEABLE | LMEM_ZEROINIT) :
            LocalAlloc(LPTR, cRoom * sizeof(CHILD));

         if (!pNew)
            dwError = ERROR_NOT_ENOUGH_MEMORY;
         else {
            kept.pChildren = pNew;
            BOOL bStep = StepFor(&kept, pnUsed, entry.szName, COUNTOF(entry.szName), entry.szUrl);

            /* One without an address is shown all the same, and counted as left behind when its folder is saved. */
            if (!bStep)
               entry.szUrl[0] = CHAR_NULL;
            if (bStep || (!bRoot && (kept.pChildren[kept.c].pszStep = StrDupW(L"")) != NULL)) {
               if (entry.bFolder && bStep)
                  StrCatBuffW(entry.szUrl, L"/", COUNTOF(entry.szUrl));
               if (ppEntries)
                  ReadDetails(pDetails, pidl, &entry);
               if (pDevices && pDevices->c < NETDEVICES_MAX) {
                  NETDEVICE *pDevice = &pDevices->a[pDevices->c++];

                  pDevice->bMedia = bMedia;
                  lstrcpynW(pDevice->szName, entry.szName, COUNTOF(pDevice->szName));
                  lstrcpynW(pDevice->szUrl, entry.szUrl, COUNTOF(pDevice->szUrl));
               }
               pEntries[kept.c] = entry;
               kept.pChildren[kept.c].bFolder = entry.bFolder;
               kept.pChildren[kept.c].bMedia = bMedia;
               kept.pChildren[kept.c++].pidl = pidl;
               pidl = NULL;
            }
         }
      }
      CoTaskMemFree(pidl);
   }

   if (pDetails)
      IShellFolder2_Release(pDetails);
   if (pEnum)
      IEnumIDList_Release(pEnum);
   if (pFolder)
      IShellFolder_Release(pFolder);
   LocalFree(pnUsed);
   if (!dwError && ppEntries) {
      *ppEntries = pEntries;
      *pc = kept.c;
      NetIndexSort(pEntries, kept.c);
   }
   else
      LocalFree(pEntries);
   if (dwError)
      FreeKept(&kept);
   else
      Keep(&kept);
   return dwError;
}

/* What an address stands for, for CoTaskMemFree: out of what is kept, or its folder is read, and so on up to the root. */
static LPITEMIDLIST
Find(const NETWAITER *pWaiter, LPCWSTR pszUrl, INT nDepth, DWORD *pdwError)
{
   WCHAR szFolder[NETPATH_CCH], szStep[NETPATH_CCH];
   LPITEMIDLIST pidl;
   INT cch, i;

   lstrcpynW(szFolder, pszUrl, COUNTOF(szFolder));
   cch = lstrlenW(szFolder);
   if (cch > SCHEME_CCH && szFolder[cch - 1] == L'/')
      szFolder[--cch] = CHAR_NULL;
   for (i = cch; i > SCHEME_CCH && szFolder[i - 1] != L'/'; i--)
      ;
   if (i == cch || nDepth >= DEPTH_MAX) {
      *pdwError = ERROR_INVALID_NAME;
      return NULL;
   }
   lstrcpynW(szStep, szFolder + i, COUNTOF(szStep));
   szFolder[i] = CHAR_NULL;

   pidl = FindKept(szFolder, szStep);
   if (!pidl) {
      *pdwError = ReadFolder(pWaiter, szFolder, nDepth + 1, NULL, NULL, NULL);
      if (*pdwError)
         return NULL;
      pidl = FindKept(szFolder, szStep);
   }
   *pdwError = pidl ? NO_ERROR : i == SCHEME_CCH ? ERROR_DEVICE_NOT_CONNECTED : ERROR_FILE_NOT_FOUND;
   return pidl;
}

LPITEMIDLIST
NetDeviceId(const NETWAITER *pWaiter, LPCWSTR pszUrl, DWORD *pdwError)
{
   return Find(pWaiter, pszUrl, 0, pdwError);
}

DWORD
NetDeviceReadAgain(const NETWAITER *pWaiter, LPCWSTR pszFolder)
{
   return ReadFolder(pWaiter, pszFolder, 0, NULL, NULL, NULL);
}

NETDEVICEHAS
NetDeviceHas(LPCWSTR pszFolder, LPCWSTR pszStep)
{
   NETDEVICEHAS has = NETDEVICE_UNKNOWN;
   INT i, j;

   if (!Lock())
      return has;
   for (i = 0; i < KEPT_MAX; i++) {
      if (!s_aKept[i].pidl || lstrcmpW(s_aKept[i].szUrl, pszFolder))
         continue;
      has = NETDEVICE_HASNOT;
      for (j = 0; j < s_aKept[i].c; j++)
         if (!lstrcmpW(s_aKept[i].pChildren[j].pszStep, pszStep))
            has = s_aKept[i].pChildren[j].bFolder ? NETDEVICE_HASFOLDER : NETDEVICE_HASFILE;
   }
   Unlock();
   return has;
}

BOOL
NetDeviceIsMedia(LPCWSTR pszUrl)
{
   WCHAR szStep[NETPATH_CCH];
   BOOL bMedia = TRUE;
   INT i, j;

   if (!NetDeviceIs(pszUrl))
      return FALSE;
   lstrcpynW(szStep, pszUrl + SCHEME_CCH, COUNTOF(szStep));
   szStep[StrCSpnW(szStep, L"/")] = CHAR_NULL;
   if (!Lock())
      return TRUE;
   for (i = 0; i < KEPT_MAX; i++)
      for (j = 0; j < s_aKept[i].c && !lstrcmpW(s_aKept[i].szUrl, SCHEME); j++)
         if (!lstrcmpW(s_aKept[i].pChildren[j].pszStep, szStep))
            bMedia = s_aKept[i].pChildren[j].bMedia;
   Unlock();
   return bMedia;
}

DWORD
NetDeviceList(const NETWAITER *pWaiter, LPCWSTR pszUrl, NETENTRY **ppEntries, INT *pc)
{
   HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
   DWORD dwError = NetDeviceIs(pszUrl) ? ReadFolder(pWaiter, pszUrl, 0, ppEntries, pc, NULL) : ERROR_INVALID_NAME;

   if (SUCCEEDED(hr))
      CoUninitialize();
   return dwError;
}

/* ---- A file ---- */

static DWORD
PassOn(const NETWAITER *pWaiter, IStream *pStream, HTTPSINK pfnSink, VOID *pvSink)
{
   BYTE *pb = LocalAlloc(LMEM_FIXED, PIECE_CB);
   ULONGLONG cbAll = 0, cbCame = 0;
   DWORD dwError = pb ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
   STATSTG stat;
   HRESULT hr;
   ULONG cb;

   if (SUCCEEDED(IStream_Stat(pStream, &stat, STATFLAG_NONAME)))
      cbAll = stat.cbSize.QuadPart;
   while (!dwError) {
      if (!NetWaits(pWaiter)) {
         dwError = ERROR_CANCELLED;
         break;
      }
      cb = 0;
      hr = pStream->lpVtbl->Read(pStream, pb, PIECE_CB, &cb);
      if (FAILED(hr))
         dwError = ErrorOf(hr);
      else if (cb > PIECE_CB)
         dwError = ERROR_INVALID_DATA;
      else if (!cb) {
         /* It ends before it is all there: no file, above all no empty one. */
         if (cbCame < cbAll)
            dwError = ERROR_HANDLE_EOF;
         break;
      }
      else
         dwError = pfnSink(pvSink, pb, cb, cbAll);
      cbCame += cb;
   }
   LocalFree(pb);
   return dwError;
}

DWORD
NetDeviceGet(const NETWAITER *pWaiter, LPCWSTR pszUrl, HTTPSINK pfnSink, VOID *pvSink)
{
   HRESULT hrInit = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE), hr;
   DWORD dwError = ERROR_INVALID_NAME;
   LPITEMIDLIST pidl = NetDeviceIs(pszUrl) ? Find(pWaiter, pszUrl, 0, &dwError) : NULL;
   IShellFolder *pFolder = NULL;
   LPCITEMIDLIST pidlChild;
   IStream *pStream = NULL;

   if (pidl) {
      hr = SHBindToParent(pidl, &IID_IShellFolder, (VOID **)&pFolder, &pidlChild);
      if (SUCCEEDED(hr))
         hr = IShellFolder_BindToStorage(pFolder, pidlChild, NULL, &IID_IStream, (VOID **)&pStream);
      if (SUCCEEDED(hr) && pStream) {
         dwError = PassOn(pWaiter, pStream, pfnSink, pvSink);
         IStream_Release(pStream);
      }
      else
         dwError = FAILED(hr) ? ErrorOf(hr) : ERROR_GEN_FAILURE;
      if (pFolder)
         IShellFolder_Release(pFolder);
      CoTaskMemFree(pidl);
   }
   if (SUCCEEDED(hrInit))
      CoUninitialize();
   return dwError;
}

/* ---- In a thread of their own ---- */

typedef struct {
   HWND hwnd;
   UINT uMsg;
   WPARAM nJob;
   WCHAR szUrl[NETPATH_CCH];
} ASKED;

static BOOL
Begin(LPTHREAD_START_ROUTINE pfn, HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszUrl)
{
   ASKED *pAsked = LocalAlloc(LPTR, sizeof(*pAsked));
   HANDLE hThread;

   if (!pAsked)
      return FALSE;
   pAsked->hwnd = hwnd;
   pAsked->uMsg = uMsg;
   pAsked->nJob = nJob;
   lstrcpynW(pAsked->szUrl, pszUrl, COUNTOF(pAsked->szUrl));
   hThread = CreateThread(NULL, 0, pfn, pAsked, 0, NULL);
   if (!hThread) {
      LocalFree(pAsked);
      return FALSE;
   }
   CloseHandle(hThread);
   return TRUE;
}

static volatile LONG s_nAlways = 1;

static VOID
WaitAlways(NETWAITER *pWaiter, HWND hwnd)
{
   pWaiter->hwnd = hwnd;
   pWaiter->pnNow = &s_nAlways;
   pWaiter->nJob = 1;
}

/* One looks at a time, however often it is asked: a device can take long to answer. */
static volatile LONG s_cFind;
static WPARAM volatile s_nFind;

static DWORD WINAPI
FindThread(LPVOID pv)
{
   ASKED *pAsked = pv;
   NETDEVICES *pDevices;
   NETWAITER waiter;
   WPARAM nFind;
   LONG c;
   HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

   WaitAlways(&waiter, pAsked->hwnd);
   do {
      c = s_cFind;
      nFind = s_nFind;
      pDevices = LocalAlloc(LPTR, sizeof(*pDevices));
      if (pDevices) {
         if (ReadFolder(&waiter, SCHEME, 0, NULL, NULL, pDevices))
            pDevices->c = -1;
         if (!Parcel_Post(pAsked->hwnd, pAsked->uMsg, nFind, pDevices))
            LocalFree(pDevices);
      }
   } while (InterlockedCompareExchange(&s_cFind, 0, c) != c);
   if (SUCCEEDED(hr))
      CoUninitialize();
   LocalFree(pAsked);
   return 0;
}

BOOL
NetDeviceFind(HWND hwnd, UINT uMsg, WPARAM nSearch)
{
   s_nFind = nSearch;
   if (InterlockedIncrement(&s_cFind) > 1)
      return TRUE;                     /* the one that looks does so once more */
   if (Begin(FindThread, hwnd, uMsg, nSearch, L""))
      return TRUE;
   InterlockedExchange(&s_cFind, 0);
   return FALSE;
}

/* ---- Properties ---- */

static DWORD WINAPI
PropertiesThread(LPVOID pv)
{
   ASKED *pAsked = pv;
   HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
   LPITEMIDLIST pidl;
   NETWAITER waiter;
   DWORD dwError;
   VOID *pvCopy = NULL;

   WaitAlways(&waiter, pAsked->hwnd);
   pidl = Find(&waiter, pAsked->szUrl, 0, &dwError);
   if (pidl) {
      pvCopy = LocalAlloc(LPTR, ILGetSize(pidl));
      if (pvCopy)
         CopyMemory(pvCopy, pidl, ILGetSize(pidl));
      CoTaskMemFree(pidl);
   }
   if (!pvCopy)
      PostMessage(pAsked->hwnd, pAsked->uMsg, pAsked->nJob, 0);
   else if (!Parcel_Post(pAsked->hwnd, pAsked->uMsg, pAsked->nJob, pvCopy))
      LocalFree(pvCopy);
   if (SUCCEEDED(hr))
      CoUninitialize();
   LocalFree(pAsked);
   return 0;
}

BOOL
NetDeviceAskProperties(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszUrl)
{
   return NetDeviceIs(pszUrl) && Begin(PropertiesThread, hwnd, uMsg, nJob, pszUrl);
}

BOOL
NetDeviceShowProperties(HWND hwnd, const VOID *pv)
{
   SHELLEXECUTEINFO sei;

   ZeroMemory(&sei, sizeof(sei));
   sei.cbSize = sizeof(sei);
   sei.fMask = SEE_MASK_INVOKEIDLIST | SEE_MASK_FLAG_NO_UI;
   sei.hwnd = hwnd;
   sei.lpVerb = L"properties";
   sei.lpIDList = (VOID *)pv;
   sei.nShow = SW_SHOWNORMAL;
   return ShellExecuteEx(&sei);
}
