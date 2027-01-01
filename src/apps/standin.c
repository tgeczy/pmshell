/*
 * STANDIN.C
 *   Stands in for a folder window of Explorer's: it can be found, has a
 *   view, and the view can be told to select.
 *
 *   What it takes was learned from the Files app (MIT License), see
 *   "Projects we learned from" in the README.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "standin.h"

/* Most of what follows only has to be there; what it is given it does not look at. */
#ifdef _MSC_VER
#pragma warning(disable: 4100 4152)
#else
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

#define FROM_WEB(p)     CONTAINING_RECORD(p, STANDIN, web)
#define FROM_PROV(p)    CONTAINING_RECORD(p, STANDIN, prov)
#define FROM_VIEW(p)    CONTAINING_RECORD(p, STANDIN, view)
#define FROM_DUAL(p)    CONTAINING_RECORD(p, STANDIN, dual)

/* The memory is not ours, so nothing is freed at the last Release. */
static HRESULT Ask(STANDIN *ps, REFIID riid, void **ppv)
{
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IDispatch) ||
        IsEqualIID(riid, &IID_IWebBrowser) || IsEqualIID(riid, &IID_IWebBrowserApp))
        *ppv = &ps->web;
    else if (IsEqualIID(riid, &IID_IServiceProvider))
        *ppv = &ps->prov;
    else if (IsEqualIID(riid, &IID_IShellView) || IsEqualIID(riid, &IID_IOleWindow))
        *ppv = &ps->view;
    else if (IsEqualIID(riid, &IID_IShellFolderViewDual))
        *ppv = &ps->dual;
    else
    {
        *ppv = NULL;
        return E_NOINTERFACE;
    }

    InterlockedIncrement(&ps->cRefs);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Web_QueryInterface(IWebBrowserApp *p, REFIID riid, void **ppv)
{
    return Ask(FROM_WEB(p), riid, ppv);
}

static ULONG STDMETHODCALLTYPE Web_AddRef(IWebBrowserApp *p)
{
    return InterlockedIncrement(&FROM_WEB(p)->cRefs);
}

static ULONG STDMETHODCALLTYPE Web_Release(IWebBrowserApp *p)
{
    return InterlockedDecrement(&FROM_WEB(p)->cRefs);
}

static HRESULT STDMETHODCALLTYPE Web_GetTypeInfoCount(IWebBrowserApp *p, UINT *pc)
{
    *pc = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Web_GetTypeInfo(IWebBrowserApp *p, UINT i, LCID l, ITypeInfo **ppti)
{
    *ppti = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE Web_GetIDsOfNames(IWebBrowserApp *p, REFIID riid, LPOLESTR *ppsz, UINT c, LCID l,
    DISPID *pid)
{
    return DISP_E_UNKNOWNNAME;
}

static HRESULT STDMETHODCALLTYPE Web_Invoke(IWebBrowserApp *p, DISPID id, REFIID riid, LCID l, WORD w,
    DISPPARAMS *pdp, VARIANT *pv, EXCEPINFO *pei, UINT *pu)
{
    return DISP_E_MEMBERNOTFOUND;
}

/*
 * A folder window is a browser to Windows. Of all that a browser can do
 * nobody asks here: there is one answer for each number of arguments.
 */
static HRESULT STDMETHODCALLTYPE Web_No0(IWebBrowserApp *p)
{
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE Web_No1(IWebBrowserApp *p, void *pv)
{
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE Web_No2(IWebBrowserApp *p, void *pv1, void *pv2)
{
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE Web_Navigate(IWebBrowserApp *p, BSTR bstr, VARIANT *pv1, VARIANT *pv2,
    VARIANT *pv3, VARIANT *pv4)
{
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE Web_PutProperty(IWebBrowserApp *p, BSTR bstr, VARIANT v)
{
    return E_NOTIMPL;
}

/* The document in it, and all it belongs to, is itself. */
static HRESULT STDMETHODCALLTYPE Web_GetSelf(IWebBrowserApp *p, IDispatch **ppdisp)
{
    *ppdisp = (IDispatch *)p;
    Web_AddRef(p);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Web_GetBusy(IWebBrowserApp *p, VARIANT_BOOL *pb)
{
    *pb = VARIANT_FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Web_GetHWND(IWebBrowserApp *p, SHANDLE_PTR *phwnd)
{
    *phwnd = (SHANDLE_PTR)FROM_WEB(p)->hwnd;
    return S_OK;
}

static IWebBrowserAppVtbl vtblWeb;

static void FillWeb(void)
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

static HRESULT STDMETHODCALLTYPE Prov_QueryInterface(IServiceProvider *p, REFIID riid, void **ppv)
{
    return Ask(FROM_PROV(p), riid, ppv);
}

static ULONG STDMETHODCALLTYPE Prov_AddRef(IServiceProvider *p)
{
    return InterlockedIncrement(&FROM_PROV(p)->cRefs);
}

static ULONG STDMETHODCALLTYPE Prov_Release(IServiceProvider *p)
{
    return InterlockedDecrement(&FROM_PROV(p)->cRefs);
}

static HRESULT STDMETHODCALLTYPE Prov_QueryService(IServiceProvider *p, REFGUID rguid, REFIID riid, void **ppv)
{
    return Ask(FROM_PROV(p), riid, ppv);
}

static IServiceProviderVtbl vtblProv = {
    Prov_QueryInterface, Prov_AddRef, Prov_Release, Prov_QueryService
};

static HRESULT STDMETHODCALLTYPE View_QueryInterface(IShellView *p, REFIID riid, void **ppv)
{
    return Ask(FROM_VIEW(p), riid, ppv);
}

static ULONG STDMETHODCALLTYPE View_AddRef(IShellView *p)
{
    return InterlockedIncrement(&FROM_VIEW(p)->cRefs);
}

static ULONG STDMETHODCALLTYPE View_Release(IShellView *p)
{
    return InterlockedDecrement(&FROM_VIEW(p)->cRefs);
}

static HRESULT STDMETHODCALLTYPE View_GetWindow(IShellView *p, HWND *phwnd)
{
    *phwnd = FROM_VIEW(p)->hwnd;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE View_ContextSensitiveHelp(IShellView *p, BOOL b)
{
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE View_TranslateAccelerator(IShellView *p, MSG *pmsg)
{
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE View_EnableModeless(IShellView *p, BOOL b)
{
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE View_UIActivate(IShellView *p, UINT u)
{
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE View_Refresh(IShellView *p)
{
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE View_CreateViewWindow(IShellView *p, IShellView *pBefore, LPCFOLDERSETTINGS pfs,
    IShellBrowser *psb, RECT *prc, HWND *phwnd)
{
    *phwnd = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE View_DestroyViewWindow(IShellView *p)
{
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE View_GetCurrentInfo(IShellView *p, LPFOLDERSETTINGS pfs)
{
    ZeroMemory(pfs, sizeof(*pfs));
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE View_AddPropertySheetPages(IShellView *p, DWORD dw, LPFNSVADDPROPSHEETPAGE pfn,
    LPARAM l)
{
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE View_SaveViewState(IShellView *p)
{
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE View_SelectItem(IShellView *p, LPCITEMIDLIST pidlItem, SVSIF uFlags)
{
    if (pidlItem != NULL && (uFlags & (SVSI_SELECT | SVSI_FOCUSED | SVSI_EDIT)))
        FROM_VIEW(p)->pfnSelected(FROM_VIEW(p), pidlItem);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE View_GetItemObject(IShellView *p, UINT u, REFIID riid, void **ppv)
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

BOOL StandIn_IsWhole(const void *pv, SIZE_T cb)
{
    const BYTE *pb = (const BYTE *)pv;
    USHORT cbItem;

    while (cb >= sizeof(USHORT))
    {
        cbItem = *(const UNALIGNED USHORT *)pb;
        if (cbItem == 0)
            return TRUE;
        if (cbItem < sizeof(USHORT) || cbItem > cb)
            return FALSE;
        pb += cbItem;
        cb -= cbItem;
    }
    return FALSE;
}

LPITEMIDLIST StandIn_ReadIdList(const VARIANT *pv)
{
    SAFEARRAY *psa;

    if (pv == NULL || (V_VT(pv) & ~VT_BYREF) != (VT_ARRAY | VT_UI1))
        return NULL;

    psa = (V_VT(pv) & VT_BYREF) ? *V_ARRAYREF(pv) : V_ARRAY(pv);
    if (psa == NULL || psa->cDims != 1 || psa->cbElements != 1 ||
        !StandIn_IsWhole(psa->pvData, psa->rgsabound[0].cElements))
        return NULL;
    return ILClone((LPCITEMIDLIST)psa->pvData);
}

static HRESULT STDMETHODCALLTYPE Dual_QueryInterface(IShellFolderViewDual *p, REFIID riid, void **ppv)
{
    return Ask(FROM_DUAL(p), riid, ppv);
}

static ULONG STDMETHODCALLTYPE Dual_AddRef(IShellFolderViewDual *p)
{
    return InterlockedIncrement(&FROM_DUAL(p)->cRefs);
}

static ULONG STDMETHODCALLTYPE Dual_Release(IShellFolderViewDual *p)
{
    return InterlockedDecrement(&FROM_DUAL(p)->cRefs);
}

static HRESULT STDMETHODCALLTYPE Dual_GetTypeInfoCount(IShellFolderViewDual *p, UINT *pc)
{
    *pc = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Dual_GetTypeInfo(IShellFolderViewDual *p, UINT i, LCID l, ITypeInfo **ppti)
{
    *ppti = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE Dual_GetIDsOfNames(IShellFolderViewDual *p, REFIID riid, LPOLESTR *ppsz, UINT c,
    LCID l, DISPID *pid)
{
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE Dual_Invoke(IShellFolderViewDual *p, DISPID id, REFIID riid, LCID l, WORD w,
    DISPPARAMS *pdp, VARIANT *pv, EXCEPINFO *pei, UINT *pu)
{
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE Dual_GetNothing(IShellFolderViewDual *p, IDispatch **ppdisp)
{
    *ppdisp = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE Dual_SelectItem(IShellFolderViewDual *p, VARIANT *pv, int nFlags)
{
    LPITEMIDLIST pidl = StandIn_ReadIdList(pv);

    if (pidl == NULL)
        return E_INVALIDARG;

    if (nFlags & (SVSI_SELECT | SVSI_FOCUSED | SVSI_EDIT))
        FROM_DUAL(p)->pfnSelected(FROM_DUAL(p), pidl);
    ILFree(pidl);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Dual_PopupItemMenu(IShellFolderViewDual *p, FolderItem *pfi, VARIANT vx, VARIANT vy,
    BSTR *pbs)
{
    *pbs = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE Dual_GetViewOptions(IShellFolderViewDual *p, LONG *pl)
{
    *pl = 0;
    return S_OK;
}

static IShellFolderViewDualVtbl vtblDual = {
    Dual_QueryInterface, Dual_AddRef, Dual_Release,
    Dual_GetTypeInfoCount, Dual_GetTypeInfo, Dual_GetIDsOfNames, Dual_Invoke,
    Dual_GetNothing, Dual_GetNothing, (PVOID)Dual_GetNothing, (PVOID)Dual_GetNothing, (PVOID)Dual_GetNothing,
    Dual_SelectItem, Dual_PopupItemMenu, Dual_GetNothing, Dual_GetViewOptions
};

void StandIn_Init(STANDIN *ps, HWND hwnd, void (*pfnSelected)(STANDIN *, LPCITEMIDLIST))
{
    FillWeb();
    ps->web.lpVtbl = &vtblWeb;
    ps->prov.lpVtbl = &vtblProv;
    ps->view.lpVtbl = &vtblView;
    ps->dual.lpVtbl = &vtblDual;
    ps->cRefs = 1;
    ps->hwnd = hwnd;
    ps->pfnSelected = pfnSelected;
}

IDispatch *StandIn_GetDispatch(STANDIN *ps)
{
    return (IDispatch *)&ps->web;
}
