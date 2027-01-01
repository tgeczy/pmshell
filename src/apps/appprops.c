/*
 * APPPROPS.C
 *   What Windows knows of a program.
 *
 *   A program is in the registry under its name if it set itself up there,
 *   and in the folder of all apps if it is in the Start Menu. A packaged
 *   app has a manifest, see manifest.h.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "appprops.h"
#include "manifest.h"
#include "util.h"

#define KEY_CCH     320

typedef HRESULT (WINAPI *GETSTOREPROC)(PCWSTR, IBindCtx *, GETPROPERTYSTOREFLAGS, REFIID, void **);

/* System.AppUserModel.HostEnvironment and .ToastActivatorCLSID, System.ItemNameDisplay. */
static const PROPERTYKEY c_keyEnvironment =
    { { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 14 };
static const PROPERTYKEY c_keyToastClass =
    { { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 26 };
static const PROPERTYKEY c_keyName =
    { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 10 };

/* FALSE if there is no such thing. What came is for PropVariantClear. */
static BOOL GetProperty(const WCHAR *pszApp, const PROPERTYKEY *pkey, PROPVARIANT *ppv)
{
    GETSTOREPROC pfnGetStore = (GETSTOREPROC)(void *)GetProcAddress(GetModuleHandleW(L"shell32.dll"),
        "SHGetPropertyStoreFromParsingName");
    WCHAR szPath[2 * MAX_PATH];
    IPropertyStore *pStore;
    BOOL fGot;

    ZeroMemory(ppv, sizeof(*ppv));
    Str_Copy(szPath, ARRAYSIZE(szPath), L"shell:AppsFolder\\");
    Str_Cat(szPath, ARRAYSIZE(szPath), pszApp);

    if (pfnGetStore == NULL ||
        FAILED(pfnGetStore(szPath, NULL, GPS_DEFAULT, &IID_IPropertyStore, (void **)&pStore)))
        return FALSE;

    fGot = SUCCEEDED(IPropertyStore_GetValue(pStore, pkey, ppv)) && ppv->vt != VT_EMPTY;
    IPropertyStore_Release(pStore);
    return fGot;
}

/* The user's own registration, or that for everyone. "" if there is none. */
static BOOL GetRegistered(const WCHAR *pszApp, const WCHAR *pszValue, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szKey[KEY_CCH];
    DWORD cb = cchOut * sizeof(WCHAR);
    DWORD dwType = 0;

    pszOut[0] = L'\0';
    Str_Copy(szKey, ARRAYSIZE(szKey), L"AppUserModelId\\");
    Str_Cat(szKey, ARRAYSIZE(szKey), pszApp);
    if (SHGetValueW(HKEY_CLASSES_ROOT, szKey, pszValue, &dwType, pszOut, &cb) != ERROR_SUCCESS || dwType != REG_SZ)
        pszOut[0] = L'\0';
    return pszOut[0] != L'\0';
}

UINT AppProps_GetEnvironment(const WCHAR *pszApp)
{
    PROPVARIANT pv;
    UINT u = 0;

    if (GetProperty(pszApp, &c_keyEnvironment, &pv))
    {
        if (pv.vt == VT_UI4)
            u = pv.ulVal;
        PropVariantClear(&pv);
    }

    return u;
}

void AppProps_GetName(const WCHAR *pszApp, WCHAR *pszOut, UINT cchOut)
{
    PROPVARIANT pv;

    /* "ms-resource:..." is only where the name is kept. */
    if (GetRegistered(pszApp, L"DisplayName", pszOut, cchOut) &&
        StrCmpNIW(pszOut, L"ms-resource:", 12) != 0 && pszOut[0] != L'@')
        return;

    pszOut[0] = L'\0';
    if (GetProperty(pszApp, &c_keyName, &pv))
    {
        if (pv.vt == VT_LPWSTR && pv.pwszVal != NULL)
            Str_Copy(pszOut, cchOut, pv.pwszVal);
        else if (pv.vt == VT_BSTR && pv.bstrVal != NULL)
            Str_Copy(pszOut, cchOut, pv.bstrVal);
        PropVariantClear(&pv);
    }
}

BOOL AppProps_GetToastClass(const WCHAR *pszApp, CLSID *pclsid)
{
    WCHAR szClass[64];
    PROPVARIANT pv;
    BOOL fGot = FALSE;

    if (GetRegistered(pszApp, L"CustomActivator", szClass, ARRAYSIZE(szClass)) &&
        SUCCEEDED(CLSIDFromString(szClass, pclsid)))
        return TRUE;

    if (GetProperty(pszApp, &c_keyToastClass, &pv))
    {
        fGot = pv.vt == VT_CLSID && pv.puuid != NULL;
        if (fGot)
            *pclsid = *pv.puuid;
        PropVariantClear(&pv);
    }

    return fGot || Manifest_GetToastClass(pszApp, pclsid);
}
