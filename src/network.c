/*
 * NETWORK.C
 *   Whether the computer has a network: from the list of networks that
 *   Windows Vista and later keep, on Windows XP from its internet settings.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "network.h"
#include "util.h"

#define ENUM_CONNECTED  1

/* From netlistmgr.h, as far as it is used; the first seven of each are those of IDispatch. */
typedef HRESULT (STDMETHODCALLTYPE *PFNOTHER)(void);

typedef struct NET NET;
struct NET {
    const struct {
        PFNOTHER QueryInterface;
        PFNOTHER AddRef;
        ULONG (STDMETHODCALLTYPE *Release)(NET *pThis);
        PFNOTHER apfnDispatch[4];
        HRESULT (STDMETHODCALLTYPE *GetName)(NET *pThis, BSTR *pbstr);
    } *lpVtbl;
};

typedef struct NETENUM NETENUM;
struct NETENUM {
    const struct {
        PFNOTHER QueryInterface;
        PFNOTHER AddRef;
        ULONG (STDMETHODCALLTYPE *Release)(NETENUM *pThis);
        PFNOTHER apfnDispatch[4];
        PFNOTHER GetNewEnum;
        HRESULT (STDMETHODCALLTYPE *Next)(NETENUM *pThis, ULONG c, NET **ppNet, ULONG *pcGot);
    } *lpVtbl;
};

typedef struct NETLIST NETLIST;
struct NETLIST {
    const struct {
        PFNOTHER QueryInterface;
        PFNOTHER AddRef;
        ULONG (STDMETHODCALLTYPE *Release)(NETLIST *pThis);
        PFNOTHER apfnDispatch[4];
        HRESULT (STDMETHODCALLTYPE *GetNetworks)(NETLIST *pThis, int nWhich, NETENUM **ppEnum);
        PFNOTHER GetNetwork;
        PFNOTHER GetNetworkConnections;
        PFNOTHER GetNetworkConnection;
        HRESULT (STDMETHODCALLTYPE *IsConnectedToInternet)(NETLIST *pThis, VARIANT_BOOL *pf);
        HRESULT (STDMETHODCALLTYPE *IsConnected)(NETLIST *pThis, VARIANT_BOOL *pf);
    } *lpVtbl;
};

static const CLSID c_clsidList = { 0xDCB00C01, 0x570F, 0x4A9B, { 0x8D, 0x69, 0x19, 0x9F, 0xDB, 0xA5, 0x72, 0x3B } };
static const IID c_iidList = { 0xDCB00000, 0x570F, 0x4A9B, { 0x8D, 0x69, 0x19, 0x9F, 0xDB, 0xA5, 0x72, 0x3B } };

static void GetName(NETLIST *pList, WCHAR *pszName, UINT cchName)
{
    NETENUM *pEnum = NULL;
    NET *pNet = NULL;
    BSTR bstr = NULL;
    ULONG cGot = 0;

    if (FAILED(pList->lpVtbl->GetNetworks(pList, ENUM_CONNECTED, &pEnum)) || pEnum == NULL)
        return;

    if (pEnum->lpVtbl->Next(pEnum, 1, &pNet, &cGot) == S_OK && pNet != NULL)
    {
        if (SUCCEEDED(pNet->lpVtbl->GetName(pNet, &bstr)) && bstr != NULL)
        {
            Str_Copy(pszName, cchName, bstr);
            SysFreeString(bstr);
        }
        pNet->lpVtbl->Release(pNet);
    }
    pEnum->lpVtbl->Release(pEnum);
}

typedef BOOL (WINAPI *GETSTATEPROC)(DWORD *pfFlags, DWORD dwReserved);

static int GetOld(void)
{
    HMODULE hInet = LoadLibraryW(L"wininet.dll");
    GETSTATEPROC pfn = hInet ? (GETSTATEPROC)(void *)GetProcAddress(hInet, "InternetGetConnectedState") : NULL;
    DWORD fFlags = 0;
    BOOL fConnected = pfn != NULL && pfn(&fFlags, 0);

    if (hInet != NULL)
        FreeLibrary(hInet);
    return fConnected ? NETWORK_INTERNET : NETWORK_NONE;
}

int Network_Get(WCHAR *pszName, UINT cchName)
{
    NETLIST *pList = NULL;
    VARIANT_BOOL fInternet = VARIANT_FALSE;
    VARIANT_BOOL fConnected = VARIANT_FALSE;

    pszName[0] = L'\0';
    if (FAILED(CoCreateInstance(&c_clsidList, NULL, CLSCTX_ALL, &c_iidList, (void **)&pList)))
        return GetOld();

    pList->lpVtbl->IsConnectedToInternet(pList, &fInternet);
    pList->lpVtbl->IsConnected(pList, &fConnected);
    if (fConnected)
        GetName(pList, pszName, cchName);
    pList->lpVtbl->Release(pList);

    return fInternet ? NETWORK_INTERNET : fConnected ? NETWORK_LOCAL : NETWORK_NONE;
}
