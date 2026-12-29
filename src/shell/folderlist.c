/*
 * FOLDERLIST.C
 *   Windows 7 and older: the list of folder windows, while PMShell is the
 *   shell.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "folderlist.h"
#include "standin.h"
#include "util.h"

/* Of what is asked for in one go, the first file is shown: they are all in the same folder. */
#define SHOW_MS         100

/* Several programs may ask at the same time. */
#define PLACES          4

typedef struct PLACE {
    STANDIN      standin;           /* first: from it the place is known */
    LPITEMIDLIST pidl;
} PLACE;

static PLACE    s_aPlaces[PLACES];
static int      s_iNext;
static BOOL   (*s_pfnShow)(const WCHAR *);
static WCHAR    s_szShow[MAX_PATH];
static UINT_PTR s_idTimer;
static DWORD    s_dwClass;
static BOOL     s_fKept;

static HWND     s_hwndExplorer;
static IStream *s_pstmExplorer;

static void CALLBACK OnShow(HWND hwnd, UINT uMsg, UINT_PTR idTimer, DWORD dwTime)
{
    WCHAR szPath[MAX_PATH];

    (void)hwnd;
    (void)uMsg;
    (void)dwTime;

    KillTimer(NULL, idTimer);
    s_idTimer = 0;
    Str_Copy(szPath, ARRAYSIZE(szPath), s_szShow);
    s_pfnShow(szPath);
}

/* Whoever asks waits for the answer: the rest is done after it. */
static void OnSelected(STANDIN *ps, LPCITEMIDLIST pidlItem)
{
    LPITEMIDLIST pidl;

    if (s_idTimer != 0)
        return;

    pidl = ILCombine(((PLACE *)ps)->pidl, pidlItem);
    if (pidl != NULL && SHGetPathFromIDListW(pidl, s_szShow))
        s_idTimer = SetTimer(NULL, 0, SHOW_MS, OnShow);
    ILFree(pidl);
}

/* The folder comes as an array of bytes. */
static LPITEMIDLIST ReadFolder(const VARIANT *pv)
{
    SAFEARRAY *psa;

    if (pv == NULL || (V_VT(pv) & ~VT_BYREF) != (VT_ARRAY | VT_UI1))
        return NULL;

    psa = (V_VT(pv) & VT_BYREF) ? *V_ARRAYREF(pv) : V_ARRAY(pv);
    if (psa == NULL || psa->cDims != 1 || psa->rgsabound[0].cElements < sizeof(USHORT))
        return NULL;
    return ILClone((LPCITEMIDLIST)psa->pvData);
}

static HRESULT STDMETHODCALLTYPE List_QueryInterface(IShellWindows *p, REFIID riid, void **ppv)
{
    if (!IsEqualIID(riid, &IID_IUnknown) && !IsEqualIID(riid, &IID_IDispatch) && !IsEqualIID(riid, &IID_IShellWindows))
    {
        *ppv = NULL;
        return E_NOINTERFACE;
    }

    *ppv = p;
    return S_OK;
}

static void DropWindow(void)
{
    IStream *pstm = (IStream *)InterlockedExchangePointer((PVOID *)&s_pstmExplorer, NULL);

    if (pstm != NULL)
    {
        CoReleaseMarshalData(pstm);
        IStream_Release(pstm);
    }
}

BOOL FolderList_IsKept(void)
{
    return s_fKept;
}

IWebBrowserApp *FolderList_Take(HWND hwnd)
{
    IWebBrowserApp *pApp = NULL;
    IStream *pstm;

    /* What comes on the list is a window inside the one that is seen. */
    if (hwnd != GetAncestor(s_hwndExplorer, GA_ROOT))
        return NULL;

    pstm = (IStream *)InterlockedExchangePointer((PVOID *)&s_pstmExplorer, NULL);
    if (pstm == NULL || FAILED(CoGetInterfaceAndReleaseStream(pstm, &IID_IWebBrowserApp, (void **)&pApp)))
        return NULL;
    return pApp;
}

/* It is there as long as the program. */
static ULONG STDMETHODCALLTYPE List_AddRef(IShellWindows *p)
{
    (void)p;
    return 2;
}

static HRESULT STDMETHODCALLTYPE List_FindWindowSW(IShellWindows *p, VARIANT *pvFolder, VARIANT *pvRoot, int nClass,
    long *phwnd, int nOptions, IDispatch **ppdisp)
{
    PLACE *pp = &s_aPlaces[s_iNext];
    LPITEMIDLIST pidl = ReadFolder(pvFolder);

    (void)p;
    (void)pvRoot;
    (void)nClass;

    *phwnd = 0;
    *ppdisp = NULL;
    if (pidl == NULL || !(nOptions & SWFO_NEEDDISPATCH))
    {
        ILFree(pidl);
        return S_FALSE;
    }

    s_iNext = (s_iNext + 1) % PLACES;
    ILFree(pp->pidl);
    pp->pidl = pidl;
    *phwnd = HandleToLong(g_hwndFrame);
    *ppdisp = StandIn_GetDispatch(&pp->standin);
    IDispatch_AddRef(*ppdisp);
    return S_OK;
}

/* Explorer says first that a window is coming, and goes no further if that fails. */
static HRESULT STDMETHODCALLTYPE List_RegisterPending(IShellWindows *p, long idThread, VARIANT *pvFolder,
    VARIANT *pvRoot, int nClass, long *plCookie)
{
    (void)p;
    (void)idThread;
    (void)pvFolder;
    (void)pvRoot;
    (void)nClass;

    *plCookie = 1;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE List_OnNavigate(IShellWindows *p, long lCookie, VARIANT *pvFolder)
{
    (void)p;
    (void)lCookie;
    (void)pvFolder;
    return S_OK;
}

/* Explorer's own window. It is for another thread, and has to be packed for that. */
static HRESULT STDMETHODCALLTYPE List_Register(IShellWindows *p, IDispatch *pdisp, long hwnd, int nClass,
    long *plCookie)
{
    IStream *pstm = NULL;

    (void)p;
    (void)nClass;

    *plCookie = 1;
    if (pdisp != NULL)
        CoMarshalInterThreadInterfaceInStream(&IID_IWebBrowserApp, (IUnknown *)pdisp, &pstm);
    DropWindow();
    s_hwndExplorer = (HWND)LongToHandle(hwnd);
    InterlockedExchangePointer((PVOID *)&s_pstmExplorer, pstm);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE List_Revoke(IShellWindows *p, long lCookie)
{
    (void)p;
    (void)lCookie;
    return S_OK;
}

/* For the rest they do without. One answer for each number of arguments. */
#define LIST_NO(name, args) \
    static HRESULT STDMETHODCALLTYPE name args { return E_NOTIMPL; }

#ifdef _MSC_VER
#pragma warning(disable: 4100)
#else
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

LIST_NO(List_GetTypeInfoCount, (IShellWindows *p, UINT *pc))
LIST_NO(List_GetTypeInfo, (IShellWindows *p, UINT i, LCID lcid, ITypeInfo **ppti))
LIST_NO(List_GetIDsOfNames, (IShellWindows *p, REFIID riid, LPOLESTR *ppsz, UINT c, LCID lcid, DISPID *pid))
LIST_NO(List_Invoke, (IShellWindows *p, DISPID id, REFIID riid, LCID lcid, WORD w, DISPPARAMS *pdp, VARIANT *pv,
    EXCEPINFO *pei, UINT *pu))
LIST_NO(List_get_Count, (IShellWindows *p, long *pc))
LIST_NO(List_Item, (IShellWindows *p, VARIANT v, IDispatch **ppdisp))
LIST_NO(List_NewEnum, (IShellWindows *p, IUnknown **ppunk))
LIST_NO(List_OnActivated, (IShellWindows *p, long lCookie, VARIANT_BOOL fActive))
LIST_NO(List_OnCreated, (IShellWindows *p, long lCookie, IUnknown *punk))
LIST_NO(List_ProcessAttachDetach, (IShellWindows *p, VARIANT_BOOL fAttach))

static IShellWindowsVtbl s_vtblList = {
    List_QueryInterface, List_AddRef, List_AddRef,
    List_GetTypeInfoCount, List_GetTypeInfo, List_GetIDsOfNames, List_Invoke,
    List_get_Count, List_Item, List_NewEnum, List_Register, List_RegisterPending, List_Revoke, List_OnNavigate,
    List_OnActivated, List_FindWindowSW, List_OnCreated, List_ProcessAttachDetach
};

static IShellWindows s_list = { &s_vtblList };

static HRESULT STDMETHODCALLTYPE Factory_QueryInterface(IClassFactory *p, REFIID riid, void **ppv)
{
    *ppv = IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IClassFactory) ? p : NULL;
    return *ppv != NULL ? S_OK : E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE Factory_AddRef(IClassFactory *p)
{
    return 2;
}

static HRESULT STDMETHODCALLTYPE Factory_CreateInstance(IClassFactory *p, IUnknown *punkOuter, REFIID riid, void **ppv)
{
    *ppv = NULL;
    return punkOuter != NULL ? CLASS_E_NOAGGREGATION : IShellWindows_QueryInterface(&s_list, riid, ppv);
}

static HRESULT STDMETHODCALLTYPE Factory_LockServer(IClassFactory *p, BOOL fLock)
{
    return S_OK;
}

static IClassFactoryVtbl s_vtblFactory = {
    Factory_QueryInterface, Factory_AddRef, Factory_AddRef, Factory_CreateInstance, Factory_LockServer
};

static IClassFactory s_factory = { &s_vtblFactory };

void FolderList_Keep(BOOL fKeep, BOOL (*pfnShow)(const WCHAR *pszPath))
{
    int i;

    if (fKeep && !s_fKept && !Windows_IsAtLeast(6, 2))
    {
        s_pfnShow = pfnShow;
        for (i = 0; i < PLACES; i++)
            StandIn_Init(&s_aPlaces[i].standin, g_hwndFrame, OnSelected);
        s_fKept = SUCCEEDED(CoRegisterClassObject(&CLSID_ShellWindows, (IUnknown *)&s_factory, CLSCTX_LOCAL_SERVER,
            REGCLS_MULTIPLEUSE, &s_dwClass));
    }
    else if (!fKeep && s_fKept)
    {
        CoRevokeClassObject(s_dwClass);
        DropWindow();
        s_fKept = FALSE;
    }
}
