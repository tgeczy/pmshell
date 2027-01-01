/*
 * TOASTACT.C
 *   Tells a program that its toast was clicked, through the class it has
 *   registered for that: INotificationActivationCallback.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "toastact.h"
#include "appprops.h"
#include "frontpass.h"
#include "toastdb.h"
#include "util.h"
#include "parcel.h"

#include <objbase.h>

#define INPUTS_MAX  2

static const IID c_iidCallback =
    { 0x53E31837, 0x6600, 0x4A81, { 0x93, 0x95, 0x75, 0xCF, 0xFE, 0x74, 0x6F, 0x94 } };

/* NOTIFICATION_USER_INPUT_DATA. */
typedef struct INPUTDATA {
    const WCHAR *pszId;
    const WCHAR *pszValue;
} INPUTDATA;

typedef struct CALLBACKOBJECT {
    const struct CALLBACKVTBL {
        HRESULT (STDMETHODCALLTYPE *QueryInterface)(struct CALLBACKOBJECT *pThis, REFIID riid, void **ppv);
        ULONG   (STDMETHODCALLTYPE *AddRef)(struct CALLBACKOBJECT *pThis);
        ULONG   (STDMETHODCALLTYPE *Release)(struct CALLBACKOBJECT *pThis);
        HRESULT (STDMETHODCALLTYPE *Activate)(struct CALLBACKOBJECT *pThis, const WCHAR *pszApp,
            const WCHAR *pszArgs, const INPUTDATA *pData, ULONG cData);
    } *lpVtbl;
} CALLBACKOBJECT;

/* All that the thread needs. */
typedef struct TELLING {
    CLSID     clsid;
    WCHAR     szApp[130];
    WCHAR     szArgs[TOAST_ARGS];
    BOOL      fArgs;            /* a toast may be clicked without any */
    INPUTDATA aData[INPUTS_MAX];
    WCHAR     aszIds[INPUTS_MAX][TOAST_NAME];
    WCHAR     aszValues[INPUTS_MAX][256];
    UINT      cData;
} TELLING;

static BOOL Tell(const TELLING *pt)
{
    CALLBACKOBJECT *pCallback;
    HRESULT hr = CoCreateInstance(&pt->clsid, NULL, CLSCTX_LOCAL_SERVER, &c_iidCallback, (void **)&pCallback);

    if (FAILED(hr))
        return FALSE;

    CoAllowSetForegroundWindow((IUnknown *)pCallback, NULL);
    hr = pCallback->lpVtbl->Activate(pCallback, pt->szApp, pt->fArgs ? pt->szArgs : NULL,
        pt->cData > 0 ? pt->aData : NULL, pt->cData);
    pCallback->lpVtbl->Release(pCallback);
    return SUCCEEDED(hr);
}

static DWORD WINAPI TellThread(void *pv)
{
    TELLING *pt = pv;
    BOOL fTold = FALSE;
    WCHAR *pszApp;

    if (SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED)))
    {
        fTold = Tell(pt);
        CoUninitialize();
    }

    pszApp = fTold ? NULL : Str_Dup(pt->szApp);
    if (pszApp != NULL && !Parcel_Post(g_hwndFrame, WM_TOASTFAILED, 0, pszApp))
        Mem_Free(pszApp);
    Mem_Free(pt);
    return 0;
}

static void AddInput(TELLING *pt, const TOASTINPUT *pi)
{
    UINT i = pt->cData;

    if (pi->szId[0] == L'\0')
        return;

    Str_Copy(pt->aszIds[i], ARRAYSIZE(pt->aszIds[i]), pi->szId);
    Str_Copy(pt->aszValues[i], ARRAYSIZE(pt->aszValues[i]), pi->szValue);
    pt->aData[i].pszId = pt->aszIds[i];
    pt->aData[i].pszValue = pt->aszValues[i];
    pt->cData++;
}

BOOL ToastAct_Get(const WCHAR *pszApp, UINT uId, TOAST *pt)
{
    CLSID clsid;
    UINT cKept = 0;
    UINT i;

    if (!ToastDb_Get(uId, pt))
        return FALSE;
    if (pt->cButtons == 0 || AppProps_GetToastClass(pszApp, &clsid))
        return TRUE;

    for (i = 0; i < pt->cButtons; i++)
    {
        if (pt->aButtons[i].nKind == TOAST_PROGRAM || pt->aButtons[i].nKind == TOAST_BACKGROUND)
            continue;
        if (cKept != i)
            pt->aButtons[cKept] = pt->aButtons[i];
        cKept++;
    }

    pt->cButtons = cKept;
    pt->type.szId[0] = L'\0';
    if (cKept == 0)
        pt->choose.szId[0] = L'\0';
    return TRUE;
}

BOOL ToastAct_Tell(const WCHAR *pszApp, const TOASTACTION *pa, const TOAST *pt)
{
    TELLING *pTelling;
    HANDLE hThread;
    CLSID clsid;

    if (!AppProps_GetToastClass(pszApp, &clsid))
        return FALSE;

    pTelling = Mem_Alloc(sizeof(*pTelling));
    if (pTelling == NULL)
        return FALSE;

    ZeroMemory(pTelling, sizeof(*pTelling));
    pTelling->clsid = clsid;
    Str_Copy(pTelling->szApp, ARRAYSIZE(pTelling->szApp), pszApp);
    Str_Copy(pTelling->szArgs, ARRAYSIZE(pTelling->szArgs), pa->szArgs);
    pTelling->fArgs = pa != &pt->open || pa->szArgs[0] != L'\0';
    AddInput(pTelling, &pt->type);
    AddInput(pTelling, &pt->choose);

    FrontPass_Give();
    hThread = CreateThread(NULL, 0, TellThread, pTelling, 0, NULL);
    if (hThread == NULL)
    {
        Mem_Free(pTelling);
        return FALSE;
    }

    CloseHandle(hThread);
    return TRUE;
}
