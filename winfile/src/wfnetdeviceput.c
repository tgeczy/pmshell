/********************************************************************

   wfnetdeviceput.c

   Files and folders onto a device: see wfnetdeviceput.h.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#define COBJMACROS

#include "winfile.h"
#include "wfnetdevice.h"
#include "wfnetdeviceput.h"

#include <shlobj.h>
#include <shlwapi.h>

#define READ_AGAIN_MS   3000         /* somebody else may put something there while a large file is on its way */

/* Not all headers have these as something to link with. */
static const GUID c_clsidOperation = { 0x3ad05575, 0x8857, 0x4850, { 0x92, 0x77, 0x11, 0xb8, 0x5b, 0xdb, 0x8e, 0x09 } };
static const GUID c_iidOperation = { 0x947aab5f, 0x0a5c, 0x4c13, { 0xb4, 0xd6, 0x4b, 0xf7, 0x83, 0x6f, 0xc9, 0xf8 } };
static const GUID c_iidSink = { 0x04b0f1a7, 0x9490, 0x44bc, { 0x96, 0xe1, 0x42, 0x96, 0xa3, 0x12, 0x52, 0xe2 } };
static const GUID c_iidItem = { 0x43826d1e, 0xe718, 0x42ee, { 0xbc, 0x55, 0xa1, 0xe2, 0x61, 0xc3, 0x7b, 0xfe } };

typedef HRESULT (WINAPI *ITEMOFIDPROC)(LPCITEMIDLIST pidl, REFIID riid, VOID **ppv);
typedef HRESULT (WINAPI *ITEMOFPATHPROC)(LPCWSTR pszPath, IBindCtx *pbc, REFIID riid, VOID **ppv);

struct NETDEVICEPUT {
   const NETWAITER *pWaiter;
   BOOL bInit;
   ITEMOFIDPROC pfnItemOfId;
   ITEMOFPATHPROC pfnItemOfPath;
   WCHAR szFolder[NETPATH_CCH];
   WCHAR szRead[NETPATH_CCH];          /* the folder that was last read to see what is in it, */
   DWORD dwRead;                       /* and when */
};

/* Who is told how it goes. It lives as long as one operation, on the stack. */
typedef struct {
   IFileOperationProgressSink sink;
   NETPROGRESS *pWork;                 /* NULL for a folder */
   ULONGLONG cbFile, cbTold;
   DWORD dwError;
   HRESULT hrItem;
} SINK;

static ITEMOFIDPROC
FindItemOfId(VOID)
{
   return (ITEMOFIDPROC)(VOID *)GetProcAddress(GetModuleHandle(L"shell32.dll"), "SHCreateItemFromIDList");
}

BOOL
NetDevicePutIs(VOID)
{
   return FindItemOfId() != NULL;
}

/* ---- How it goes ---- */

static HRESULT STDMETHODCALLTYPE
SinkQuery(IFileOperationProgressSink *p, REFIID riid, VOID **ppv)
{
   if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &c_iidSink)) {
      *ppv = p;
      return S_OK;
   }
   *ppv = NULL;
   return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE
SinkCount(IFileOperationProgressSink *p)
{
   (VOID)p;
   return 1;
}

/* Waits here while the user has paused it, and Windows with us. */
static HRESULT
Tell(SINK *pSink, ULONGLONG cbNow)
{
   ULONGLONG cb;

   if (!pSink->pWork)
      return S_OK;
   cb = cbNow > pSink->cbTold ? cbNow - pSink->cbTold : 0;
   pSink->cbTold += cb;
   pSink->pWork->cbDone += cb;
   pSink->dwError = NetProgressStep(pSink->pWork, (DWORD)min(cb, MAXLONG));
   return pSink->dwError ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : S_OK;
}

static HRESULT STDMETHODCALLTYPE
SinkProgress(IFileOperationProgressSink *p, UINT nAll, UINT nNow)
{
   SINK *pSink = (SINK *)p;

   if (!nAll)
      return Tell(pSink, 0);
   nNow = min(nNow, nAll);
   return Tell(pSink, pSink->cbFile / nAll * nNow + pSink->cbFile % nAll * nNow / nAll);
}

static HRESULT STDMETHODCALLTYPE
SinkCopied(IFileOperationProgressSink *p, DWORD dwFlags, IShellItem *pItem, IShellItem *pFolder, LPCWSTR pszName, HRESULT hr,
   IShellItem *pNew)
{
   (VOID)dwFlags, (VOID)pItem, (VOID)pFolder, (VOID)pszName, (VOID)pNew;
   ((SINK *)p)->hrItem = hr;
   return S_OK;
}

static HRESULT STDMETHODCALLTYPE
SinkMade(IFileOperationProgressSink *p, DWORD dwFlags, IShellItem *pFolder, LPCWSTR pszName, LPCWSTR pszTemplate,
   DWORD dwAttributes, HRESULT hr, IShellItem *pNew)
{
   (VOID)dwFlags, (VOID)pFolder, (VOID)pszName, (VOID)pszTemplate, (VOID)dwAttributes, (VOID)pNew;
   ((SINK *)p)->hrItem = hr;
   return S_OK;
}

/* All the others say nothing that is needed. */
static HRESULT STDMETHODCALLTYPE SinkNothing(IFileOperationProgressSink *p) { (VOID)p; return S_OK; }
static HRESULT STDMETHODCALLTYPE SinkEnd(IFileOperationProgressSink *p, HRESULT hr) { (VOID)p, (VOID)hr; return S_OK; }
static HRESULT STDMETHODCALLTYPE SinkPreRename(IFileOperationProgressSink *p, DWORD dw, IShellItem *pItem, LPCWSTR psz)
   { (VOID)p, (VOID)dw, (VOID)pItem, (VOID)psz; return S_OK; }
static HRESULT STDMETHODCALLTYPE SinkPostRename(IFileOperationProgressSink *p, DWORD dw, IShellItem *pItem, LPCWSTR psz,
   HRESULT hr, IShellItem *pNew) { (VOID)p, (VOID)dw, (VOID)pItem, (VOID)psz, (VOID)hr, (VOID)pNew; return S_OK; }
static HRESULT STDMETHODCALLTYPE SinkPreMove(IFileOperationProgressSink *p, DWORD dw, IShellItem *pItem, IShellItem *pTo,
   LPCWSTR psz) { (VOID)p, (VOID)dw, (VOID)pItem, (VOID)pTo, (VOID)psz; return S_OK; }
static HRESULT STDMETHODCALLTYPE SinkPostMove(IFileOperationProgressSink *p, DWORD dw, IShellItem *pItem, IShellItem *pTo,
   LPCWSTR psz, HRESULT hr, IShellItem *pNew)
   { (VOID)p, (VOID)dw, (VOID)pItem, (VOID)pTo, (VOID)psz, (VOID)hr, (VOID)pNew; return S_OK; }
static HRESULT STDMETHODCALLTYPE SinkPreDelete(IFileOperationProgressSink *p, DWORD dw, IShellItem *pItem)
   { (VOID)p, (VOID)dw, (VOID)pItem; return S_OK; }
static HRESULT STDMETHODCALLTYPE SinkPostDelete(IFileOperationProgressSink *p, DWORD dw, IShellItem *pItem, HRESULT hr,
   IShellItem *pNew) { (VOID)p, (VOID)dw, (VOID)pItem, (VOID)hr, (VOID)pNew; return S_OK; }
static HRESULT STDMETHODCALLTYPE SinkPreNew(IFileOperationProgressSink *p, DWORD dw, IShellItem *pTo, LPCWSTR psz)
   { (VOID)p, (VOID)dw, (VOID)pTo, (VOID)psz; return S_OK; }

static IFileOperationProgressSinkVtbl s_sinkVtbl = {
   SinkQuery, SinkCount, SinkCount, SinkNothing, SinkEnd, SinkPreRename, SinkPostRename, SinkPreMove, SinkPostMove,
   SinkPreMove, SinkCopied, SinkPreDelete, SinkPostDelete, SinkPreNew, SinkMade, SinkProgress, SinkNothing, SinkNothing,
   SinkNothing
};

/* ---- One operation ---- */

static DWORD
ErrorOf(HRESULT hr)
{
   return HRESULT_FACILITY(hr) == FACILITY_WIN32 && HRESULT_CODE(hr) ? HRESULT_CODE(hr) : ERROR_GEN_FAILURE;
}

/* A new folder with this name if pszPath is NULL, and else a copy of that file. */
static DWORD
Do(NETDEVICEPUT *pPut, LPCITEMIDLIST pidlFolder, LPCWSTR pszName, LPCWSTR pszPath, ULONGLONG cb, NETPROGRESS *pWork)
{
   IFileOperation *pOperation = NULL;
   IShellItem *pFolder = NULL, *pFile = NULL;
   BOOL bAborted = FALSE;
   SINK sink;
   DWORD dwCookie;
   HRESULT hr;

   ZeroMemory(&sink, sizeof(sink));
   sink.sink.lpVtbl = &s_sinkVtbl;
   sink.pWork = pWork;
   sink.cbFile = cb;
   sink.hrItem = E_FAIL;               /* until Windows says that it is there */

   /* The user may have stopped or paused it while the folder was read. */
   if (FAILED(Tell(&sink, 0)))
      return sink.dwError;

   hr = CoCreateInstance(&c_clsidOperation, NULL, CLSCTX_ALL, &c_iidOperation, (VOID **)&pOperation);
   if (SUCCEEDED(hr))
      hr = IFileOperation_SetOperationFlags(pOperation,
         FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_NOCONFIRMMKDIR);
   if (SUCCEEDED(hr))
      hr = pPut->pfnItemOfId(pidlFolder, &c_iidItem, (VOID **)&pFolder);
   if (SUCCEEDED(hr) && pszPath)
      hr = pPut->pfnItemOfPath(pszPath, NULL, &c_iidItem, (VOID **)&pFile);
   if (SUCCEEDED(hr))
      hr = pszPath ? IFileOperation_CopyItem(pOperation, pFile, pFolder, pszName, NULL) :
         IFileOperation_NewItem(pOperation, pFolder, FILE_ATTRIBUTE_DIRECTORY, pszName, NULL, NULL);
   if (SUCCEEDED(hr))
      hr = IFileOperation_Advise(pOperation, &sink.sink, &dwCookie);
   if (SUCCEEDED(hr)) {
      hr = IFileOperation_PerformOperations(pOperation);
      if (SUCCEEDED(hr) && SUCCEEDED(IFileOperation_GetAnyOperationsAborted(pOperation, &bAborted)) && bAborted &&
         SUCCEEDED(sink.hrItem))
         hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
      if (SUCCEEDED(hr))
         hr = sink.hrItem;
      IFileOperation_Unadvise(pOperation, dwCookie);
   }
   if (pFile)
      IShellItem_Release(pFile);
   if (pFolder)
      IShellItem_Release(pFolder);
   if (pOperation)
      IFileOperation_Release(pOperation);

   if (sink.dwError)
      return sink.dwError;
   if (FAILED(hr))
      return ErrorOf(hr);
   Tell(&sink, cb);
   return NO_ERROR;
}

/* The folder it goes into, for CoTaskMemFree, its address, and the last step of the name. */
static LPITEMIDLIST
FolderFor(NETDEVICEPUT *pPut, LPCWSTR pszName, LPWSTR pszFolder, LPWSTR pszStep, DWORD *pdwError)
{
   WCHAR szUrl[NETPATH_CCH];
   INT i;

   if (!NetIndexBelow(pPut->szFolder, pszName, szUrl)) {
      *pdwError = ERROR_FILENAME_EXCED_RANGE;
      return NULL;
   }
   for (i = lstrlenW(szUrl); i > 0 && szUrl[i - 1] != L'/'; i--)
      ;
   lstrcpynW(pszStep, szUrl + i, NETPATH_CCH);
   szUrl[i] = CHAR_NULL;
   lstrcpynW(pszFolder, szUrl, NETPATH_CCH);

   /* To know what is there. */
   if (lstrcmpW(pPut->szRead, szUrl) || GetTickCount() - pPut->dwRead > READ_AGAIN_MS) {
      *pdwError = NetDeviceReadAgain(pPut->pWaiter, szUrl);
      if (*pdwError)
         return NULL;
      lstrcpynW(pPut->szRead, szUrl, COUNTOF(pPut->szRead));
      pPut->dwRead = GetTickCount();
   }
   return NetDeviceId(pPut->pWaiter, szUrl, pdwError);
}

/* What is there already. The user may have been in so many other folders meanwhile that this one is not kept. */
static DWORD
Has(NETDEVICEPUT *pPut, LPCWSTR pszFolder, LPCWSTR pszStep, NETDEVICEHAS *pHas)
{
   NETDEVICEHAS has = NetDeviceHas(pszFolder, pszStep);
   DWORD dwError = NO_ERROR;

   if (has == NETDEVICE_UNKNOWN) {
      dwError = NetDeviceReadAgain(pPut->pWaiter, pszFolder);
      has = NetDeviceHas(pszFolder, pszStep);
      if (!dwError && has == NETDEVICE_UNKNOWN)
         dwError = ERROR_RETRY;
   }
   *pHas = has;
   return dwError;
}

static LPCWSTR
LastOf(LPCWSTR pszName)
{
   LPCWSTR psz = StrRChrW(pszName, NULL, L'/');

   return psz ? psz + 1 : pszName;
}

DWORD
NetDevicePutFolder(NETDEVICEPUT *pPut, LPCWSTR pszName, NETPROGRESS *pWork)
{
   WCHAR szFolder[NETPATH_CCH], szStep[NETPATH_CCH];
   DWORD dwError;
   NETDEVICEHAS has;
   LPITEMIDLIST pidl = FolderFor(pPut, pszName, szFolder, szStep, &dwError);

   if (!pidl)
      return dwError;
   dwError = Has(pPut, szFolder, szStep, &has);
   if (!dwError && has == NETDEVICE_HASFILE)
      dwError = ERROR_FILE_EXISTS;
   else if (!dwError && has == NETDEVICE_HASNOT) {
      dwError = Do(pPut, pidl, LastOf(pszName), NULL, 0, pWork);
      pPut->szRead[0] = CHAR_NULL;     /* it is in there now */
   }
   CoTaskMemFree(pidl);
   return dwError;
}

DWORD
NetDevicePutFile(NETDEVICEPUT *pPut, LPCWSTR pszName, LPCWSTR pszPath, BOOL bReplace, ULONGLONG cb, NETPROGRESS *pWork)
{
   WCHAR szFolder[NETPATH_CCH], szStep[NETPATH_CCH];
   DWORD dwError = NO_ERROR;
   NETDEVICEHAS has = NETDEVICE_HASNOT;
   LPITEMIDLIST pidl = FolderFor(pPut, pszName, szFolder, szStep, &dwError);

   if (!pidl)
      return dwError;
   dwError = Has(pPut, szFolder, szStep, &has);
   /* Somebody has put it there since the user was asked. */
   if (!dwError && (has == NETDEVICE_HASFOLDER || (has == NETDEVICE_HASFILE && !bReplace)))
      dwError = ERROR_FILE_EXISTS;
   if (!dwError)
      dwError = Do(pPut, pidl, LastOf(pszName), pszPath, cb, pWork);
   CoTaskMemFree(pidl);
   return dwError;
}

DWORD
NetDevicePutBegin(const NETWAITER *pWaiter, LPCWSTR pszFolder, NETDEVICEPUT **ppPut)
{
   NETDEVICEPUT *pPut = LocalAlloc(LPTR, sizeof(*pPut));

   *ppPut = NULL;
   if (!pPut)
      return ERROR_NOT_ENOUGH_MEMORY;
   pPut->pWaiter = pWaiter;
   lstrcpynW(pPut->szFolder, pszFolder, COUNTOF(pPut->szFolder));
   pPut->pfnItemOfId = FindItemOfId();
   pPut->pfnItemOfPath = (ITEMOFPATHPROC)(VOID *)GetProcAddress(GetModuleHandle(L"shell32.dll"),
      "SHCreateItemFromParsingName");
   if (!pPut->pfnItemOfId || !pPut->pfnItemOfPath) {
      LocalFree(pPut);
      return ERROR_NOT_SUPPORTED;
   }
   pPut->bInit = SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
   *ppPut = pPut;
   return NO_ERROR;
}

VOID
NetDevicePutEnd(NETDEVICEPUT *pPut)
{
   if (!pPut)
      return;
   if (pPut->bInit)
      CoUninitialize();
   LocalFree(pPut);
}
