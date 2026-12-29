/********************************************************************

   wfshow.c

   "Show in folder": what is asked for is selected.

   The way it is done was learned from the Files app (MIT License), see
   "Projects we learned from" in PMShell's README.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#define COBJMACROS

#include "winfile.h"
#include "wfa11y.h"
#include "wfshow.h"

#include <exdisp.h>
#include <servprov.h>
#include <shlobj.h>
#include <shlwapi.h>

/* In wfdir.c. */
INT DirFindIndex(HWND hwndLB, LPXDTALINK lpStart, LPWSTR lpszFile);

/* Whoever asks gives up after 20 seconds. */
#define WAIT_LONGEST    21000

/* More than one file comes one by one. */
#define WAIT_NEXT       150

#define TIMER_LONGEST   1
#define TIMER_NEXT      2

#define NAMES_CCH       32000

/* Windows has two ways to write down where a folder is, and finds us only under the one that was used. */
#define PLACES_MAX      2

typedef struct _STANDIN {
   IWebBrowserApp   web;
   IServiceProvider prov;
   IShellView       view;
   LONG             cRefs;
   LPITEMIDLIST     pidl;
   LONG             lPending;
   LONG             lCookie;
   BOOL             bPending;
   BOOL             bRegistered;
} STANDIN;

static STANDIN  aStandIns[PLACES_MAX];
static HWND     hwndStand;
static HANDLE   hThreadShow;
static DWORD    dwThreadShow;
static WCHAR    szShown[MAXPATHLEN];
static LPWSTR   pszCollected;            /* by the thread that stands in */
static LPWSTR   pszNames;                /* for the one that has the windows */

static UINT
GetShowMessage(VOID)
{
   static UINT uMsg;

   if (!uMsg)
      uMsg = RegisterWindowMessage(L"PMShellShowInFolder");
   return uMsg;
}

static VOID
GiveNames(LPWSTR psz)
{
   LPWSTR pszOld = (LPWSTR)InterlockedExchangePointer((PVOID *)&pszNames, psz);

   if (pszOld)
      LocalFree(pszOld);

   /* Without a window yet, they are taken when the list is filled. */
   if (hwndFrame)
      PostMessage(hwndFrame, GetShowMessage(), 0, 0);
}

/* No name can have a quote in it. */
static VOID
AddName(LPWSTR *ppszNames, LPCWSTR pszName)
{
   INT cch;

   if (!*ppszNames)
      *ppszNames = (LPWSTR)LocalAlloc(LPTR, NAMES_CCH * sizeof(WCHAR));
   if (!*ppszNames)
      return;

   cch = lstrlen(*ppszNames);
   if (cch + lstrlen(pszName) + 4 < NAMES_CCH)
      wsprintf(*ppszNames + cch, cch ? L" \"%s\"" : L"\"%s\"", pszName);
}

/*--------------------------------------------------------------------------*/
/* What stands in for the window: it can be found, has a view, and the view can be told to select. */
/*--------------------------------------------------------------------------*/

/* Most of what follows only has to be there; what it is given it does not look at. */
#ifdef _MSC_VER
#pragma warning(disable: 4100 4152)
#else
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

#define FROM_WEB(p)     CONTAINING_RECORD(p, STANDIN, web)
#define FROM_PROV(p)    CONTAINING_RECORD(p, STANDIN, prov)
#define FROM_VIEW(p)    CONTAINING_RECORD(p, STANDIN, view)

/* They are not allocated, and the thread takes them off the list before it ends. */
static HRESULT
Ask(STANDIN *ps, REFIID riid, void **ppv)
{
   if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IDispatch) ||
       IsEqualIID(riid, &IID_IWebBrowser) || IsEqualIID(riid, &IID_IWebBrowserApp))
      *ppv = &ps->web;
   else if (IsEqualIID(riid, &IID_IServiceProvider))
      *ppv = &ps->prov;
   else if (IsEqualIID(riid, &IID_IShellView) || IsEqualIID(riid, &IID_IOleWindow))
      *ppv = &ps->view;
   else {
      *ppv = NULL;
      return E_NOINTERFACE;
   }

   InterlockedIncrement(&ps->cRefs);
   return S_OK;
}

static HRESULT STDMETHODCALLTYPE
Web_QueryInterface(IWebBrowserApp *p, REFIID riid, void **ppv) { return Ask(FROM_WEB(p), riid, ppv); }
static ULONG STDMETHODCALLTYPE
Web_AddRef(IWebBrowserApp *p) { return InterlockedIncrement(&FROM_WEB(p)->cRefs); }
static ULONG STDMETHODCALLTYPE
Web_Release(IWebBrowserApp *p) { return InterlockedDecrement(&FROM_WEB(p)->cRefs); }

static HRESULT STDMETHODCALLTYPE
Web_GetTypeInfoCount(IWebBrowserApp *p, UINT *pc)
{
   *pc = 0;
   return S_OK;
}

static HRESULT STDMETHODCALLTYPE
Web_GetTypeInfo(IWebBrowserApp *p, UINT i, LCID l, ITypeInfo **ppti)
{
   *ppti = NULL;
   return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE
Web_GetIDsOfNames(IWebBrowserApp *p, REFIID riid, LPOLESTR *ppsz, UINT c, LCID l, DISPID *pid)
{
   return DISP_E_UNKNOWNNAME;
}

static HRESULT STDMETHODCALLTYPE
Web_Invoke(IWebBrowserApp *p, DISPID id, REFIID riid, LCID l, WORD w, DISPPARAMS *pdp, VARIANT *pv, EXCEPINFO *pei,
   UINT *pu)
{
   return DISP_E_MEMBERNOTFOUND;
}

/* A folder window is a browser to Windows. Of all a browser can do nobody asks here: one answer for each number of arguments. */
static HRESULT STDMETHODCALLTYPE Web_No0(IWebBrowserApp *p) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE Web_No1(IWebBrowserApp *p, void *pv) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE Web_No2(IWebBrowserApp *p, void *pv1, void *pv2) { return E_NOTIMPL; }

static HRESULT STDMETHODCALLTYPE
Web_Navigate(IWebBrowserApp *p, BSTR bstr, VARIANT *pv1, VARIANT *pv2, VARIANT *pv3, VARIANT *pv4) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE
Web_PutProperty(IWebBrowserApp *p, BSTR bstr, VARIANT v) { return E_NOTIMPL; }

/* The document in it, and all it belongs to, is itself. */
static HRESULT STDMETHODCALLTYPE
Web_GetSelf(IWebBrowserApp *p, IDispatch **ppdisp)
{
   *ppdisp = (IDispatch *)p;
   Web_AddRef(p);
   return S_OK;
}

static HRESULT STDMETHODCALLTYPE
Web_GetBusy(IWebBrowserApp *p, VARIANT_BOOL *pb)
{
   *pb = VARIANT_FALSE;
   return S_OK;
}

static HRESULT STDMETHODCALLTYPE
Web_GetHWND(IWebBrowserApp *p, SHANDLE_PTR *phwnd)
{
   *phwnd = (SHANDLE_PTR)hwndStand;
   return S_OK;
}

static IWebBrowserAppVtbl vtblWeb;

static VOID
FillWeb(VOID)
{
   IWebBrowserAppVtbl *pv = &vtblWeb;

   pv->QueryInterface = Web_QueryInterface;
   pv->AddRef = Web_AddRef;
   pv->Release = Web_Release;
   pv->GetTypeInfoCount = Web_GetTypeInfoCount;
   pv->GetTypeInfo = Web_GetTypeInfo;
   pv->GetIDsOfNames = Web_GetIDsOfNames;
   pv->Invoke = Web_Invoke;

   pv->GoBack = pv->GoForward = pv->GoHome = pv->GoSearch = pv->Refresh = pv->Stop = pv->Quit = Web_No0;
   pv->Navigate = Web_Navigate;
   pv->PutProperty = Web_PutProperty;
   pv->GetProperty = (PVOID)Web_No2;
   pv->ClientToWindow = (PVOID)Web_No2;
   pv->Refresh2 = (PVOID)Web_No1;

   pv->get_Application = pv->get_Parent = pv->get_Container = pv->get_Document = Web_GetSelf;
   pv->get_Busy = Web_GetBusy;
   pv->get_HWND = Web_GetHWND;

   pv->get_TopLevelContainer = pv->get_Visible = pv->get_StatusBar = pv->get_MenuBar = pv->get_FullScreen =
      (PVOID)Web_No1;
   pv->put_Visible = pv->put_StatusBar = pv->put_MenuBar = pv->put_FullScreen = (PVOID)Web_No1;
   pv->get_Left = pv->get_Top = pv->get_Width = pv->get_Height = (PVOID)Web_No1;
   pv->put_Left = pv->put_Top = pv->put_Width = pv->put_Height = (PVOID)Web_No1;
   pv->get_Type = pv->get_LocationName = pv->get_LocationURL = pv->get_Name = pv->get_FullName = pv->get_Path =
      pv->get_StatusText = (PVOID)Web_No1;
   pv->put_StatusText = (PVOID)Web_No1;
   pv->get_ToolBar = (PVOID)Web_No1;
   pv->put_ToolBar = (PVOID)Web_No1;
}

static HRESULT STDMETHODCALLTYPE
Prov_QueryInterface(IServiceProvider *p, REFIID riid, void **ppv) { return Ask(FROM_PROV(p), riid, ppv); }
static ULONG STDMETHODCALLTYPE
Prov_AddRef(IServiceProvider *p) { return InterlockedIncrement(&FROM_PROV(p)->cRefs); }
static ULONG STDMETHODCALLTYPE
Prov_Release(IServiceProvider *p) { return InterlockedDecrement(&FROM_PROV(p)->cRefs); }

static HRESULT STDMETHODCALLTYPE
Prov_QueryService(IServiceProvider *p, REFGUID rguid, REFIID riid, void **ppv)
{
   return Ask(FROM_PROV(p), riid, ppv);
}

static IServiceProviderVtbl vtblProv = {
   Prov_QueryInterface, Prov_AddRef, Prov_Release, Prov_QueryService
};

static HRESULT STDMETHODCALLTYPE
View_QueryInterface(IShellView *p, REFIID riid, void **ppv) { return Ask(FROM_VIEW(p), riid, ppv); }
static ULONG STDMETHODCALLTYPE
View_AddRef(IShellView *p) { return InterlockedIncrement(&FROM_VIEW(p)->cRefs); }
static ULONG STDMETHODCALLTYPE
View_Release(IShellView *p) { return InterlockedDecrement(&FROM_VIEW(p)->cRefs); }

static HRESULT STDMETHODCALLTYPE
View_GetWindow(IShellView *p, HWND *phwnd)
{
   *phwnd = hwndStand;
   return S_OK;
}

static HRESULT STDMETHODCALLTYPE View_ContextSensitiveHelp(IShellView *p, BOOL b) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE View_TranslateAccelerator(IShellView *p, MSG *pmsg) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE View_EnableModeless(IShellView *p, BOOL b) { return S_OK; }
static HRESULT STDMETHODCALLTYPE View_UIActivate(IShellView *p, UINT u) { return S_OK; }
static HRESULT STDMETHODCALLTYPE View_Refresh(IShellView *p) { return S_OK; }

static HRESULT STDMETHODCALLTYPE
View_CreateViewWindow(IShellView *p, IShellView *pBefore, LPCFOLDERSETTINGS pfs, IShellBrowser *psb, RECT *prc,
   HWND *phwnd)
{
   *phwnd = NULL;
   return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE View_DestroyViewWindow(IShellView *p) { return S_OK; }

static HRESULT STDMETHODCALLTYPE
View_GetCurrentInfo(IShellView *p, LPFOLDERSETTINGS pfs)
{
   ZeroMemory(pfs, sizeof(*pfs));
   return S_OK;
}

static HRESULT STDMETHODCALLTYPE
View_AddPropertySheetPages(IShellView *p, DWORD dw, LPFNSVADDPROPSHEETPAGE pfn, LPARAM l) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE View_SaveViewState(IShellView *p) { return S_OK; }

static HRESULT STDMETHODCALLTYPE
View_SelectItem(IShellView *p, LPCITEMIDLIST pidlItem, SVSIF uFlags)
{
   LPITEMIDLIST pidl;
   WCHAR szPath[MAXPATHLEN];

   if (!pidlItem || !(uFlags & (SVSI_SELECT | SVSI_FOCUSED | SVSI_EDIT)))
      return S_OK;

   pidl = ILCombine(FROM_VIEW(p)->pidl, pidlItem);
   if (!pidl)
      return E_OUTOFMEMORY;

   if (SHGetPathFromIDList(pidl, szPath))
      AddName(&pszCollected, PathFindFileName(szPath));
   ILFree(pidl);

   SetTimer(hwndStand, TIMER_NEXT, WAIT_NEXT, NULL);
   return S_OK;
}

static HRESULT STDMETHODCALLTYPE
View_GetItemObject(IShellView *p, UINT u, REFIID riid, void **ppv)
{
   *ppv = NULL;
   return E_NOINTERFACE;
}

static IShellViewVtbl vtblView = {
   View_QueryInterface, View_AddRef, View_Release,
   View_GetWindow, View_ContextSensitiveHelp,
   View_TranslateAccelerator, View_EnableModeless, View_UIActivate, View_Refresh, View_CreateViewWindow,
   View_DestroyViewWindow, View_GetCurrentInfo, View_AddPropertySheetPages, View_SaveViewState,
   View_SelectItem, View_GetItemObject
};

/*--------------------------------------------------------------------------*/
/* The list of folder windows. */
/*--------------------------------------------------------------------------*/

static BOOL
MakePlace(VARIANT *pv, LPCITEMIDLIST pidl)
{
   UINT cb = ILGetSize(pidl);
   SAFEARRAY *psa = SafeArrayCreateVector(VT_UI1, 0, cb);

   VariantInit(pv);
   if (!psa)
      return FALSE;

   CopyMemory(psa->pvData, pidl, cb);
   V_VT(pv) = VT_ARRAY | VT_UI1;
   V_ARRAY(pv) = psa;
   return TRUE;
}

/* The one that opens the folder is waited for only if it is on the list as coming, and then as there. */
static VOID
StandIn(IShellWindows *psw, STANDIN *ps)
{
   VARIANT vPlace, vEmpty;

   ps->web.lpVtbl = &vtblWeb;
   ps->prov.lpVtbl = &vtblProv;
   ps->view.lpVtbl = &vtblView;
   ps->cRefs = 1;

   VariantInit(&vEmpty);
   if (!MakePlace(&vPlace, ps->pidl))
      return;

   ps->bPending = SUCCEEDED(IShellWindows_RegisterPending(psw, GetCurrentThreadId(), &vPlace, &vEmpty, SWC_BROWSER,
      &ps->lPending));
   ps->bRegistered = SUCCEEDED(IShellWindows_Register(psw, (IDispatch *)&ps->web, HandleToLong(hwndStand), SWC_BROWSER,
      &ps->lCookie));
   if (ps->bRegistered)
      IShellWindows_OnNavigate(psw, ps->lCookie, &vPlace);
   VariantClear(&vPlace);
}

static VOID
StandOut(IShellWindows *psw, STANDIN *ps)
{
   if (ps->bRegistered)
      IShellWindows_Revoke(psw, ps->lCookie);
   if (ps->bPending && !(ps->bRegistered && ps->lPending == ps->lCookie))
      IShellWindows_Revoke(psw, ps->lPending);
   if (ps->bRegistered)
      CoDisconnectObject((IUnknown *)&ps->web, 0);
   ILFree(ps->pidl);
}

static INT
FindPlaces(VOID)
{
   IShellFolder *psf;
   INT c = 0;

   if (SUCCEEDED(SHParseDisplayName(szShown, NULL, &aStandIns[c].pidl, 0, NULL)) && aStandIns[c].pidl)
      c++;

   if (SUCCEEDED(SHGetDesktopFolder(&psf))) {
      if (SUCCEEDED(IShellFolder_ParseDisplayName(psf, NULL, NULL, szShown, NULL, &aStandIns[c].pidl, NULL)) &&
          aStandIns[c].pidl) {
         if (c > 0 && ILGetSize(aStandIns[0].pidl) == ILGetSize(aStandIns[c].pidl) &&
             !memcmp(aStandIns[0].pidl, aStandIns[c].pidl, ILGetSize(aStandIns[c].pidl)))
            ILFree(aStandIns[c].pidl);
         else
            c++;
      }
      IShellFolder_Release(psf);
   }

   return c;
}

static DWORD WINAPI
ShowThread(LPVOID pv)
{
   IShellWindows *psw;
   MSG msg;
   INT c, i;

   if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)))
      return 0;

   /* Windows 7 has the list only while Explorer runs. */
   if (SUCCEEDED(CoCreateInstance(&CLSID_ShellWindows, NULL, CLSCTX_ALL, &IID_IShellWindows, (void **)&psw))) {
      hwndStand = CreateWindow(L"STATIC", NULL, WS_POPUP, 0, 0, 0, 0, NULL, NULL, hAppInstance, NULL);
      c = hwndStand ? FindPlaces() : 0;
      FillWeb();
      for (i = 0; i < c; i++)
         StandIn(psw, &aStandIns[i]);

      if (c)
         SetTimer(hwndStand, TIMER_LONGEST, WAIT_LONGEST, NULL);
      while (c && GetMessage(&msg, NULL, 0, 0) > 0) {
         if (msg.message == WM_TIMER && msg.hwnd == hwndStand)
            break;
         DispatchMessage(&msg);
      }

      for (i = 0; i < c; i++)
         StandOut(psw, &aStandIns[i]);
      if (hwndStand)
         DestroyWindow(hwndStand);
      IShellWindows_Release(psw);
   }

   if (pszCollected)
      GiveNames(pszCollected);

   CoUninitialize();
   return 0;
}

VOID
ShowBegin(LPCWSTR pszFolder)
{
   lstrcpyn(szShown, pszFolder, COUNTOF(szShown));
   hThreadShow = CreateThread(NULL, 0, ShowThread, NULL, 0, &dwThreadShow);
}

VOID
ShowBeginFile(LPWSTR pszPath)
{
   LPWSTR psz = NULL;

   PathRemoveBackslash(pszPath);
   AddName(&psz, PathFindFileName(pszPath));
   PathRemoveFileSpec(pszPath);
   if (psz)
      GiveNames(psz);
}

/*--------------------------------------------------------------------------*/
/* In our own window. */
/*--------------------------------------------------------------------------*/

BOOL
ShowSelect(HWND hwndLB, LPXDTALINK lpStart)
{
   LPWSTR pszAll = (LPWSTR)InterlockedExchangePointer((PVOID *)&pszNames, NULL);
   LPWSTR psz = pszAll;
   WCHAR szName[MAXPATHLEN];
   INT iFirst = -1;
   INT i;

   if (!pszAll)
      return FALSE;

   while ((psz = GetNextFile(psz, szName, COUNTOF(szName))) != NULL) {
      i = DirFindIndex(hwndLB, lpStart, szName);
      if (i < 0)
         continue;

      if (iFirst < 0) {
         iFirst = i;
         SendMessage(hwndLB, LB_SETSEL, FALSE, -1);
      }
      A11ySelectQuietly(hwndLB, i);
   }
   LocalFree(pszAll);

   if (iFirst < 0)
      return FALSE;

   SendMessage(hwndLB, LB_SETANCHORINDEX, iFirst, 0L);
   SendMessage(hwndLB, LB_SETCARETINDEX, iFirst, 0L);
   SetFocus(hwndLB);
   return TRUE;
}

/* The list may be there already when the program says which file it means. If not, ShowSelect is called as it is filled. */
BOOL
ShowOnMessage(UINT uMsg)
{
   HWND hwnd, hwndDir;
   LPXDTALINK lpStart;

   if (uMsg < 0xC000 || uMsg != GetShowMessage())
      return FALSE;

   hwnd = (HWND)SendMessage(hwndMDIClient, WM_MDIGETACTIVE, 0, 0L);
   hwndDir = hwnd ? HasDirWindow(hwnd) : NULL;
   lpStart = hwndDir ? (LPXDTALINK)GetWindowLongPtr(hwndDir, GWL_HDTA) : NULL;
   if (lpStart)
      ShowSelect(GetDlgItem(hwndDir, IDCW_LISTBOX), lpStart);
   return TRUE;
}

/* On the list, a window that is gone would be found by the next one that asks. */
VOID
ShowEnd(VOID)
{
   if (!hThreadShow)
      return;

   PostThreadMessage(dwThreadShow, WM_QUIT, 0, 0);
   WaitForSingleObject(hThreadShow, 2000);
   CloseHandle(hThreadShow);
   hThreadShow = NULL;
}
