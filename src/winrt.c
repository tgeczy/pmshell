/*
 * WINRT.C
 *   Calling the Windows Runtime from plain C.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "winrt.h"
#include "util.h"

typedef void *RTSTRING;

typedef struct RTOBJECT {
    void **ppfn;
} RTOBJECT;

typedef ULONG   (WINAPI *PFNRELEASE)(void *pThis);
typedef HRESULT (WINAPI *PFNCALL)(void *pThis);
typedef HRESULT (WINAPI *PFNQUERY)(void *pThis, const GUID *piid, void *pOut);
typedef HRESULT (WINAPI *PFNGET)(void *pThis, void *pOut);
typedef HRESULT (WINAPI *PFNGETBYNUMBER)(void *pThis, UINT u, void *pOut);
typedef HRESULT (WINAPI *PFNGETBYNAME)(void *pThis, RTSTRING hstr, void *pOut);

/* The first six functions are the same in every interface. */
enum {
    ALL_QUERYINTERFACE          = 0,
    ALL_RELEASE                 = 2,
    ASYNCINFO_STATUS            = 7,
    OPERATION_GETRESULTS        = 8
};

enum { ASYNC_STARTED, ASYNC_COMPLETED };

static const GUID c_iidAsyncInfo =
    { 0x00000036, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

typedef HRESULT      (WINAPI *PFNINITIALIZE)(int nType);
typedef void         (WINAPI *PFNUNINITIALIZE)(void);
typedef HRESULT      (WINAPI *PFNGETFACTORY)(RTSTRING hstrClass, const GUID *piid, void **ppv);
typedef HRESULT      (WINAPI *PFNCREATESTRING)(const WCHAR *psz, UINT cch, RTSTRING *phstr);
typedef HRESULT      (WINAPI *PFNDELETESTRING)(RTSTRING hstr);
typedef const WCHAR *(WINAPI *PFNGETBUFFER)(RTSTRING hstr, UINT *pcch);

/* Windows 8 and later have these. */
static PFNINITIALIZE   s_pfnInitialize;
static PFNUNINITIALIZE s_pfnUninitialize;
static PFNGETFACTORY   s_pfnGetFactory;
static PFNCREATESTRING s_pfnCreateString;
static PFNDELETESTRING s_pfnDeleteString;
static PFNGETBUFFER    s_pfnGetBuffer;

BOOL WinRT_Begin(int nType)
{
    HMODULE hmod = LoadLibraryW(L"combase.dll");

    if (hmod == NULL)
        return FALSE;

    s_pfnInitialize = (PFNINITIALIZE)(void *)GetProcAddress(hmod, "RoInitialize");
    s_pfnUninitialize = (PFNUNINITIALIZE)(void *)GetProcAddress(hmod, "RoUninitialize");
    s_pfnGetFactory = (PFNGETFACTORY)(void *)GetProcAddress(hmod, "RoGetActivationFactory");
    s_pfnCreateString = (PFNCREATESTRING)(void *)GetProcAddress(hmod, "WindowsCreateString");
    s_pfnDeleteString = (PFNDELETESTRING)(void *)GetProcAddress(hmod, "WindowsDeleteString");
    s_pfnGetBuffer = (PFNGETBUFFER)(void *)GetProcAddress(hmod, "WindowsGetStringRawBuffer");

    return s_pfnInitialize != NULL && s_pfnUninitialize != NULL && s_pfnGetFactory != NULL &&
        s_pfnCreateString != NULL && s_pfnDeleteString != NULL && s_pfnGetBuffer != NULL &&
        SUCCEEDED(s_pfnInitialize(nType));
}

void WinRT_End(void)
{
    s_pfnUninitialize();
}

void *WinRT_GetFactory(const WCHAR *pszClass, const GUID *piid)
{
    RTSTRING hstrClass = NULL;
    void *pvFactory = NULL;

    if (FAILED(s_pfnCreateString(pszClass, (UINT)lstrlenW(pszClass), &hstrClass)))
        return NULL;
    if (FAILED(s_pfnGetFactory(hstrClass, piid, &pvFactory)))
        pvFactory = NULL;
    s_pfnDeleteString(hstrClass);
    return pvFactory;
}

void WinRT_Release(void *pv)
{
    if (pv != NULL)
        ((PFNRELEASE)((RTOBJECT *)pv)->ppfn[ALL_RELEASE])(pv);
}

void *WinRT_Query(void *pv, const GUID *piid)
{
    void *pvOut = NULL;

    if (pv == NULL || FAILED(((PFNQUERY)((RTOBJECT *)pv)->ppfn[ALL_QUERYINTERFACE])(pv, piid, &pvOut)))
        return NULL;
    return pvOut;
}

BOOL WinRT_Call(void *pv, int iFunction)
{
    return pv != NULL && SUCCEEDED(((PFNCALL)((RTOBJECT *)pv)->ppfn[iFunction])(pv));
}

void *WinRT_Get(void *pv, int iFunction)
{
    void *pvOut = NULL;

    if (pv == NULL || FAILED(((PFNGET)((RTOBJECT *)pv)->ppfn[iFunction])(pv, &pvOut)))
        return NULL;
    return pvOut;
}

void *WinRT_GetByNumber(void *pv, int iFunction, UINT u)
{
    void *pvOut = NULL;

    if (pv == NULL || FAILED(((PFNGETBYNUMBER)((RTOBJECT *)pv)->ppfn[iFunction])(pv, u, &pvOut)))
        return NULL;
    return pvOut;
}

void *WinRT_GetByName(void *pv, int iFunction, const WCHAR *pszName)
{
    RTSTRING hstr = NULL;
    void *pvOut = NULL;

    if (pv == NULL || FAILED(s_pfnCreateString(pszName, (UINT)lstrlenW(pszName), &hstr)))
        return NULL;
    if (FAILED(((PFNGETBYNAME)((RTOBJECT *)pv)->ppfn[iFunction])(pv, hstr, &pvOut)))
        pvOut = NULL;
    s_pfnDeleteString(hstr);
    return pvOut;
}

UINT WinRT_GetNumber(void *pv, int iFunction)
{
    UINT u = 0;

    if (pv == NULL || FAILED(((PFNGET)((RTOBJECT *)pv)->ppfn[iFunction])(pv, &u)))
        return 0;
    return u;
}

BOOL WinRT_AddString(void *pv, int iFunction, WCHAR *pszOut, UINT cchOut)
{
    RTSTRING hstr = WinRT_Get(pv, iFunction);
    const WCHAR *psz;
    BOOL fAdded;

    /* An empty string is NULL here. */
    if (hstr == NULL)
        return FALSE;

    psz = s_pfnGetBuffer(hstr, NULL);
    fAdded = psz != NULL && psz[0] != L'\0';
    if (fAdded)
        Str_Cat(pszOut, cchOut, psz);

    s_pfnDeleteString(hstr);
    return fAdded;
}

BOOL WinRT_Wait(void *pvOperation, DWORD dwMost, HANDLE hStop)
{
    DWORD dwBegan = GetTickCount();
    void *pvInfo = NULL;
    UINT nStatus;

    if (pvOperation == NULL ||
        FAILED(((PFNQUERY)((RTOBJECT *)pvOperation)->ppfn[ALL_QUERYINTERFACE])(pvOperation, &c_iidAsyncInfo, &pvInfo)))
        return FALSE;

    while ((nStatus = WinRT_GetNumber(pvInfo, ASYNCINFO_STATUS)) == ASYNC_STARTED && GetTickCount() - dwBegan < dwMost)
    {
        if (hStop == NULL)
            Sleep(10);
        else if (WaitForSingleObject(hStop, 10) != WAIT_TIMEOUT)
            break;
    }

    WinRT_Release(pvInfo);
    return nStatus == ASYNC_COMPLETED;
}

void *WinRT_GetAnswer(void *pvOperation, DWORD dwMost, HANDLE hStop)
{
    return WinRT_Wait(pvOperation, dwMost, hStop) ? WinRT_Get(pvOperation, OPERATION_GETRESULTS) : NULL;
}
