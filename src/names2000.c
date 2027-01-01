/*
 * NAMES2000.C
 *   The names for screen readers, on Windows 2000: see names2000.h.
 *
 *   A window that has been given a name is watched for one message: the
 *   question for its accessible object. The answer is an object of ours
 *   around the one that Windows has for it. It knows the names, and passes
 *   everything else on.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#if defined(__MINGW32__) && !defined(_WIN64)

#define COBJMACROS
#include "names2000.h"
#include <ole2.h>
#include <oleacc.h>

typedef LRESULT (WINAPI *LRESULTFROMOBJECT)(REFIID, WPARAM, LPUNKNOWN);
typedef HRESULT (WINAPI *CREATESTDOBJECT)(HWND, LONG, REFIID, void **);

/* What a window has been given: words of its own, or somebody to ask. */
typedef struct GIVEN {
    WNDPROC         pfnBefore;
    BSTR            bstrName;
    BSTR            bstrDescription;
    IAccPropServer *pServer;
} GIVEN;

/* How a window and a line in it are named to the one who is asked. */
typedef struct IDENTITY {
    HWND  hwnd;
    DWORD idObject;
    DWORD idChild;
} IDENTITY;

/* The object around that of Windows. It may live longer than the window. */
typedef struct WRAPPER {
    IAccessible  iface;         /* first: this is what the screen reader has */
    LONG         cRefs;
    HWND         hwnd;
    IAccessible *pInner;
} WRAPPER;

static const WCHAR c_szGiven[] = L"PMShellNames";
static LRESULTFROMOBJECT s_pfnLresult;
static CREATESTDOBJECT   s_pfnCreateStd;

static GIVEN *GivenTo(HWND hwnd)
{
    return (GIVEN *)GetPropW(hwnd, c_szGiven);
}

/* ---- The object ---- */

#define INNER(pThis)    (((WRAPPER *)(pThis))->pInner)

/* What whoever is asked says of the window or of a line in it. FALSE if that is for Windows to say. */
static BOOL AskServer(IAccessible *pThis, const VARIANT *pvarChild, const MSAAPROPID *pidProp, VARIANT *pvarOut)
{
    HWND hwnd = ((WRAPPER *)pThis)->hwnd;
    GIVEN *pg = GivenTo(hwnd);
    IDENTITY id;
    BOOL fHas = FALSE;

    if (pg == NULL || pg->pServer == NULL || pvarChild->vt != VT_I4)
        return FALSE;

    id.hwnd = hwnd;
    id.idObject = (DWORD)OBJID_CLIENT;
    id.idChild = (DWORD)pvarChild->lVal;
    VariantInit(pvarOut);
    if (FAILED(IAccPropServer_GetPropValue(pg->pServer, (const BYTE *)&id, sizeof(id), *pidProp, pvarOut, &fHas)))
        return FALSE;
    return fHas;
}

static BOOL IsItself(const VARIANT *pvarChild)
{
    return pvarChild->vt == VT_I4 && pvarChild->lVal == CHILDID_SELF;
}

static HRESULT Copy(BSTR bstr, BSTR *pbstrOut)
{
    *pbstrOut = SysAllocString(bstr);
    return *pbstrOut != NULL ? S_OK : E_OUTOFMEMORY;
}

static ULONG STDMETHODCALLTYPE Acc_AddRef(IAccessible *pThis)
{
    return (ULONG)InterlockedIncrement(&((WRAPPER *)pThis)->cRefs);
}

static ULONG STDMETHODCALLTYPE Acc_Release(IAccessible *pThis)
{
    LONG cRefs = InterlockedDecrement(&((WRAPPER *)pThis)->cRefs);

    if (cRefs == 0)
    {
        IAccessible_Release(INNER(pThis));
        LocalFree(pThis);
    }
    return (ULONG)cRefs;
}

/* Which window it is, and the lines in it one after the other, are for Windows to say. */
static HRESULT STDMETHODCALLTYPE Acc_QueryInterface(IAccessible *pThis, REFIID riid, void **ppv)
{
    if (!IsEqualIID(riid, &IID_IUnknown) && !IsEqualIID(riid, &IID_IDispatch) && !IsEqualIID(riid, &IID_IAccessible))
        return IAccessible_QueryInterface(INNER(pThis), riid, ppv);

    Acc_AddRef(pThis);
    *ppv = pThis;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Acc_GetTypeInfoCount(IAccessible *pThis, UINT *pcInfo)
{
    return IAccessible_GetTypeInfoCount(INNER(pThis), pcInfo);
}

static HRESULT STDMETHODCALLTYPE Acc_GetTypeInfo(IAccessible *pThis, UINT iInfo, LCID lcid, ITypeInfo **ppInfo)
{
    return IAccessible_GetTypeInfo(INNER(pThis), iInfo, lcid, ppInfo);
}

static HRESULT STDMETHODCALLTYPE Acc_GetIDsOfNames(IAccessible *pThis, REFIID riid, LPOLESTR *ppszNames, UINT cNames,
    LCID lcid, DISPID *pidDisp)
{
    return IAccessible_GetIDsOfNames(INNER(pThis), riid, ppszNames, cNames, lcid, pidDisp);
}

/* By way of the description of the interface, so that it comes back to the functions here. */
static HRESULT STDMETHODCALLTYPE Acc_Invoke(IAccessible *pThis, DISPID idMember, REFIID riid, LCID lcid, WORD wFlags,
    DISPPARAMS *pParams, VARIANT *pvarResult, EXCEPINFO *pExcept, UINT *piArgument)
{
    ITypeInfo *pInfo;
    HRESULT hr = IAccessible_GetTypeInfo(INNER(pThis), 0, lcid, &pInfo);

    (void)riid;
    if (FAILED(hr))
        return hr;

    hr = ITypeInfo_Invoke(pInfo, pThis, idMember, wFlags, pParams, pvarResult, pExcept, piArgument);
    ITypeInfo_Release(pInfo);
    return hr;
}

static HRESULT STDMETHODCALLTYPE Acc_get_accParent(IAccessible *pThis, IDispatch **ppParent)
{
    return IAccessible_get_accParent(INNER(pThis), ppParent);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accChildCount(IAccessible *pThis, LONG *pcChildren)
{
    return IAccessible_get_accChildCount(INNER(pThis), pcChildren);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accChild(IAccessible *pThis, VARIANT varChild, IDispatch **ppChild)
{
    return IAccessible_get_accChild(INNER(pThis), varChild, ppChild);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accName(IAccessible *pThis, VARIANT varChild, BSTR *pbstr)
{
    GIVEN *pg = GivenTo(((WRAPPER *)pThis)->hwnd);
    VARIANT var;

    if (AskServer(pThis, &varChild, &PROPID_ACC_NAME, &var))
    {
        *pbstr = var.bstrVal;
        return S_OK;
    }
    if (pg != NULL && pg->bstrName != NULL && IsItself(&varChild))
        return Copy(pg->bstrName, pbstr);
    return IAccessible_get_accName(INNER(pThis), varChild, pbstr);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accValue(IAccessible *pThis, VARIANT varChild, BSTR *pbstr)
{
    VARIANT var;

    if (AskServer(pThis, &varChild, &PROPID_ACC_VALUE, &var))
    {
        *pbstr = var.bstrVal;
        return S_OK;
    }
    return IAccessible_get_accValue(INNER(pThis), varChild, pbstr);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accDescription(IAccessible *pThis, VARIANT varChild, BSTR *pbstr)
{
    GIVEN *pg = GivenTo(((WRAPPER *)pThis)->hwnd);

    if (pg != NULL && pg->bstrDescription != NULL && IsItself(&varChild))
        return Copy(pg->bstrDescription, pbstr);
    return IAccessible_get_accDescription(INNER(pThis), varChild, pbstr);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accRole(IAccessible *pThis, VARIANT varChild, VARIANT *pvarRole)
{
    if (AskServer(pThis, &varChild, &PROPID_ACC_ROLE, pvarRole))
        return S_OK;
    return IAccessible_get_accRole(INNER(pThis), varChild, pvarRole);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accState(IAccessible *pThis, VARIANT varChild, VARIANT *pvarState)
{
    if (AskServer(pThis, &varChild, &PROPID_ACC_STATE, pvarState))
        return S_OK;
    return IAccessible_get_accState(INNER(pThis), varChild, pvarState);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accHelp(IAccessible *pThis, VARIANT varChild, BSTR *pbstr)
{
    return IAccessible_get_accHelp(INNER(pThis), varChild, pbstr);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accHelpTopic(IAccessible *pThis, BSTR *pbstrFile, VARIANT varChild,
    LONG *pidTopic)
{
    return IAccessible_get_accHelpTopic(INNER(pThis), pbstrFile, varChild, pidTopic);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accKeyboardShortcut(IAccessible *pThis, VARIANT varChild, BSTR *pbstr)
{
    return IAccessible_get_accKeyboardShortcut(INNER(pThis), varChild, pbstr);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accFocus(IAccessible *pThis, VARIANT *pvarChild)
{
    return IAccessible_get_accFocus(INNER(pThis), pvarChild);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accSelection(IAccessible *pThis, VARIANT *pvarChildren)
{
    return IAccessible_get_accSelection(INNER(pThis), pvarChildren);
}

static HRESULT STDMETHODCALLTYPE Acc_get_accDefaultAction(IAccessible *pThis, VARIANT varChild, BSTR *pbstr)
{
    return IAccessible_get_accDefaultAction(INNER(pThis), varChild, pbstr);
}

static HRESULT STDMETHODCALLTYPE Acc_accSelect(IAccessible *pThis, LONG fSelect, VARIANT varChild)
{
    return IAccessible_accSelect(INNER(pThis), fSelect, varChild);
}

static HRESULT STDMETHODCALLTYPE Acc_accLocation(IAccessible *pThis, LONG *px, LONG *py, LONG *pcx, LONG *pcy,
    VARIANT varChild)
{
    return IAccessible_accLocation(INNER(pThis), px, py, pcx, pcy, varChild);
}

static HRESULT STDMETHODCALLTYPE Acc_accNavigate(IAccessible *pThis, LONG nDirection, VARIANT varStart, VARIANT *pvarEnd)
{
    return IAccessible_accNavigate(INNER(pThis), nDirection, varStart, pvarEnd);
}

static HRESULT STDMETHODCALLTYPE Acc_accHitTest(IAccessible *pThis, LONG x, LONG y, VARIANT *pvarChild)
{
    return IAccessible_accHitTest(INNER(pThis), x, y, pvarChild);
}

static HRESULT STDMETHODCALLTYPE Acc_accDoDefaultAction(IAccessible *pThis, VARIANT varChild)
{
    VARIANT varDone;

    if (AskServer(pThis, &varChild, &PROPID_ACC_DODEFAULTACTION, &varDone))
        return S_OK;
    return IAccessible_accDoDefaultAction(INNER(pThis), varChild);
}

static HRESULT STDMETHODCALLTYPE Acc_put_accName(IAccessible *pThis, VARIANT varChild, BSTR bstr)
{
    return IAccessible_put_accName(INNER(pThis), varChild, bstr);
}

static HRESULT STDMETHODCALLTYPE Acc_put_accValue(IAccessible *pThis, VARIANT varChild, BSTR bstr)
{
    return IAccessible_put_accValue(INNER(pThis), varChild, bstr);
}

static IAccessibleVtbl s_AccVtbl = {
    Acc_QueryInterface, Acc_AddRef, Acc_Release,
    Acc_GetTypeInfoCount, Acc_GetTypeInfo, Acc_GetIDsOfNames, Acc_Invoke,
    Acc_get_accParent, Acc_get_accChildCount, Acc_get_accChild, Acc_get_accName, Acc_get_accValue,
    Acc_get_accDescription, Acc_get_accRole, Acc_get_accState, Acc_get_accHelp, Acc_get_accHelpTopic,
    Acc_get_accKeyboardShortcut, Acc_get_accFocus, Acc_get_accSelection, Acc_get_accDefaultAction,
    Acc_accSelect, Acc_accLocation, Acc_accNavigate, Acc_accHitTest, Acc_accDoDefaultAction,
    Acc_put_accName, Acc_put_accValue
};

/* ---- The window ---- */

static LRESULT AnswerFor(HWND hwnd, WPARAM wParam)
{
    IAccessible *pInner = NULL;
    WRAPPER *pw;
    LRESULT lResult;

    if (FAILED(s_pfnCreateStd(hwnd, OBJID_CLIENT, &IID_IAccessible, (void **)&pInner)) || pInner == NULL)
        return 0;

    pw = (WRAPPER *)LocalAlloc(LPTR, sizeof(*pw));
    if (pw == NULL)
    {
        IAccessible_Release(pInner);
        return 0;
    }
    pw->iface.lpVtbl = &s_AccVtbl;
    pw->cRefs = 1;
    pw->hwnd = hwnd;
    pw->pInner = pInner;

    lResult = s_pfnLresult(&IID_IAccessible, wParam, (LPUNKNOWN)pw);
    Acc_Release(&pw->iface);
    return lResult;
}

static void Clear(GIVEN *pg)
{
    SysFreeString(pg->bstrName);
    SysFreeString(pg->bstrDescription);
    pg->bstrName = NULL;
    pg->bstrDescription = NULL;
    if (pg->pServer != NULL)
        IAccPropServer_Release(pg->pServer);
    pg->pServer = NULL;
}

static LRESULT CALLBACK NamedProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    GIVEN *pg = GivenTo(hwnd);
    WNDPROC pfnBefore;
    LRESULT lResult;

    if (pg == NULL)
        return DefWindowProcW(hwnd, uMsg, wParam, lParam);
    pfnBefore = pg->pfnBefore;

    if (uMsg == WM_GETOBJECT && (LONG)lParam == OBJID_CLIENT && (pg->bstrName || pg->bstrDescription || pg->pServer))
    {
        lResult = AnswerFor(hwnd, wParam);
        if (lResult != 0)
            return lResult;
    }
    else if (uMsg == WM_NCDESTROY)
    {
        RemovePropW(hwnd, c_szGiven);
        Clear(pg);
        LocalFree(pg);
    }
    return CallWindowProcW(pfnBefore, hwnd, uMsg, wParam, lParam);
}

/* What the window has been given so far. It stays watched until it is gone: others may have come after us. */
static GIVEN *Watch(HWND hwnd)
{
    GIVEN *pg = GivenTo(hwnd);

    if (pg != NULL || GetWindowThreadProcessId(hwnd, NULL) != GetCurrentThreadId())
        return pg;

    pg = (GIVEN *)LocalAlloc(LPTR, sizeof(*pg));
    if (pg == NULL)
        return NULL;

    pg->pfnBefore = (WNDPROC)GetWindowLongW(hwnd, GWL_WNDPROC);
    if (!SetPropW(hwnd, c_szGiven, (HANDLE)pg))
    {
        LocalFree(pg);
        return NULL;
    }
    SetWindowLongW(hwnd, GWL_WNDPROC, (LONG)NamedProc);
    return pg;
}

/* ---- The service ---- */

/* It is there for as long as the program, so nobody counts. */
static ULONG STDMETHODCALLTYPE Svc_AddRef(IAccPropServices *pThis)
{
    (void)pThis;
    return 1;
}

static HRESULT STDMETHODCALLTYPE Svc_QueryInterface(IAccPropServices *pThis, REFIID riid, void **ppv)
{
    *ppv = IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IAccPropServices) ? pThis : NULL;
    return *ppv != NULL ? S_OK : E_NOINTERFACE;
}

static HRESULT STDMETHODCALLTYPE Svc_SetHwndPropStr(IAccPropServices *pThis, HWND hwnd, DWORD idObject, DWORD idChild,
    MSAAPROPID idProp, LPCWSTR pszText)
{
    GIVEN *pg;
    BSTR *pbstr;

    (void)pThis;
    if (idObject != (DWORD)OBJID_CLIENT || idChild != CHILDID_SELF ||
        (!IsEqualGUID(&idProp, &PROPID_ACC_NAME) && !IsEqualGUID(&idProp, &PROPID_ACC_DESCRIPTION)))
        return E_NOTIMPL;

    pg = Watch(hwnd);
    if (pg == NULL)
        return E_FAIL;

    pbstr = IsEqualGUID(&idProp, &PROPID_ACC_NAME) ? &pg->bstrName : &pg->bstrDescription;
    SysFreeString(*pbstr);
    *pbstr = SysAllocString(pszText);
    return S_OK;
}

/* The one who is asked says for each question whether it has the answer, so which ones it is for is not kept. */
static HRESULT STDMETHODCALLTYPE Svc_SetHwndPropServer(IAccPropServices *pThis, HWND hwnd, DWORD idObject, DWORD idChild,
    const MSAAPROPID *paidProps, int cProps, IAccPropServer *pServer, AnnoScope scope)
{
    GIVEN *pg;

    (void)pThis;
    (void)paidProps;
    (void)cProps;
    (void)scope;
    if (idObject != (DWORD)OBJID_CLIENT || idChild != CHILDID_SELF)
        return E_NOTIMPL;

    pg = Watch(hwnd);
    if (pg == NULL)
        return E_FAIL;

    IAccPropServer_AddRef(pServer);
    if (pg->pServer != NULL)
        IAccPropServer_Release(pg->pServer);
    pg->pServer = pServer;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Svc_ClearHwndProps(IAccPropServices *pThis, HWND hwnd, DWORD idObject, DWORD idChild,
    const MSAAPROPID *paidProps, int cProps)
{
    GIVEN *pg = GivenTo(hwnd);
    int i;

    (void)pThis;
    (void)idObject;
    (void)idChild;
    if (pg == NULL)
        return S_OK;

    if (pg->pServer != NULL)
    {
        Clear(pg);
        return S_OK;
    }
    for (i = 0; i < cProps; i++)
    {
        BSTR *pbstr = IsEqualGUID(&paidProps[i], &PROPID_ACC_NAME) ? &pg->bstrName :
            IsEqualGUID(&paidProps[i], &PROPID_ACC_DESCRIPTION) ? &pg->bstrDescription : NULL;

        if (pbstr != NULL)
        {
            SysFreeString(*pbstr);
            *pbstr = NULL;
        }
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Svc_DecomposeHwndIdentityString(IAccPropServices *pThis, const BYTE *pbId, DWORD cbId,
    HWND *phwnd, DWORD *pidObject, DWORD *pidChild)
{
    const IDENTITY *pid = (const IDENTITY *)pbId;

    (void)pThis;
    if (cbId != sizeof(*pid))
        return E_INVALIDARG;

    *phwnd = pid->hwnd;
    *pidObject = pid->idObject;
    *pidChild = pid->idChild;
    return S_OK;
}

/* Only what the two programs use is here; the rest stays empty. */
static IAccPropServicesVtbl s_SvcVtbl = {
    .QueryInterface = Svc_QueryInterface,
    .AddRef = Svc_AddRef,
    .Release = Svc_AddRef,
    .SetHwndPropStr = Svc_SetHwndPropStr,
    .SetHwndPropServer = Svc_SetHwndPropServer,
    .ClearHwndProps = Svc_ClearHwndProps,
    .DecomposeHwndIdentityString = Svc_DecomposeHwndIdentityString,
};
static IAccPropServices s_service = { &s_SvcVtbl };

HRESULT Names2000_Get(void **ppv)
{
    HMODULE hmod = LoadLibraryW(L"oleacc.dll");

    *ppv = NULL;
    if (hmod == NULL)
        return E_FAIL;

    s_pfnLresult = (LRESULTFROMOBJECT)(void *)GetProcAddress(hmod, "LresultFromObject");
    s_pfnCreateStd = (CREATESTDOBJECT)(void *)GetProcAddress(hmod, "CreateStdAccessibleObject");
    if (s_pfnLresult == NULL || s_pfnCreateStd == NULL)
        return E_FAIL;

    *ppv = &s_service;
    return S_OK;
}

#else

/* A file with nothing in it is not C. */
typedef int NAMES2000_NOT_NEEDED;

#endif
