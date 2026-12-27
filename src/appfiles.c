/*
 * APPFILES.C
 *   Files and addresses that an app of the Microsoft Store opens.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "appfiles.h"
#include "util.h"

/* Newer than the headers of a program made for Windows XP; older versions of Windows refuse them. */
#define ASSOC_DELEGATEEXECUTE   ((ASSOCSTR)18)
#define ASSOC_APPID             ((ASSOCSTR)21)

/* What Windows has open the files and addresses of every packaged app. */
static const WCHAR c_szPackagedOpener[] = L"{4ED3A719-CEA8-4BD9-910D-E252F997AFC2}";

/* System.AppUserModel.HostEnvironment: 1 for apps that need the host, 2 for desktop programs in a package. */
static const PROPERTYKEY c_keyEnvironment =
    { { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 14 };
#define ENVIRONMENT_DESKTOP 2

typedef HRESULT (WINAPI *GETSTOREPROC)(PCWSTR, IBindCtx *, GETPROPERTYSTOREFLAGS, REFIID, void **);

/* An app of which Windows says nothing is taken for one that needs the host. */
static BOOL IsDesktopProgram(const WCHAR *pszAppId)
{
    GETSTOREPROC pfnGetStore = (GETSTOREPROC)(void *)GetProcAddress(GetModuleHandleW(L"shell32.dll"),
        "SHGetPropertyStoreFromParsingName");
    WCHAR szPath[2 * MAX_PATH];
    IPropertyStore *pStore;
    PROPVARIANT pv;
    BOOL fDesktop = FALSE;

    Str_Copy(szPath, ARRAYSIZE(szPath), L"shell:AppsFolder\\");
    Str_Cat(szPath, ARRAYSIZE(szPath), pszAppId);

    if (pfnGetStore == NULL ||
        FAILED(pfnGetStore(szPath, NULL, GPS_DEFAULT, &IID_IPropertyStore, (void **)&pStore)))
        return FALSE;

    ZeroMemory(&pv, sizeof(pv));
    if (SUCCEEDED(IPropertyStore_GetValue(pStore, &c_keyEnvironment, &pv)))
    {
        fDesktop = pv.vt == VT_UI4 && pv.ulVal == ENVIRONMENT_DESKTOP;
        PropVariantClear(&pv);
    }
    IPropertyStore_Release(pStore);
    return fDesktop;
}

/* What Windows goes by: "ms-settings" of an address, ".mp3" of a file. NULL if there is neither. */
static const WCHAR *GetKind(const WCHAR *pszWhat, WCHAR *pszOut, UINT cchOut)
{
    const WCHAR *pszColon = StrChrW(pszWhat, L':');
    const WCHAR *pszEnd;

    /* One letter before the colon is a drive. A colon at the start is a place of Windows. */
    if (pszColon == pszWhat)
        return NULL;
    if (pszColon != NULL && pszColon - pszWhat > 1)
    {
        if ((UINT)(pszColon - pszWhat) >= cchOut)
            return NULL;
        Str_Copy(pszOut, (UINT)(pszColon - pszWhat) + 1, pszWhat);
        return pszOut;
    }

    pszEnd = PathFindExtensionW(pszWhat);
    return pszEnd[0] != L'\0' && !PathIsDirectoryW(pszWhat) ? pszEnd : NULL;
}

/* The app a shortcut leads to, "" for none: it has no path, but a place in the folder of the apps. */
static void GetLinkedApp(IShellLinkW *pLink, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szPlace[2 * MAX_PATH];
    LPITEMIDLIST pidl = NULL;
    LPCITEMIDLIST pidlLast;
    IShellFolder *pFolder;
    STRRET str;

    pszOut[0] = L'\0';
    if (IShellLinkW_GetIDList(pLink, &pidl) != S_OK || pidl == NULL)
        return;

    if (SUCCEEDED(SHBindToParent(pidl, &IID_IShellFolder, (void **)&pFolder, &pidlLast)))
    {
        if (SUCCEEDED(IShellFolder_GetDisplayNameOf(pFolder, pidlLast, SHGDN_FORPARSING, &str)) &&
            SUCCEEDED(StrRetToBufW(&str, pidlLast, szPlace, ARRAYSIZE(szPlace))) && StrChrW(szPlace, L'!') != NULL)
            Str_Copy(pszOut, cchOut, PathFindFileNameW(szPlace));
        IShellFolder_Release(pFolder);
    }
    CoTaskMemFree(pidl);
}

/* Where a shortcut leads: a path, or else an app. The other one is "". */
static void ReadLink(const WCHAR *pszLink, WCHAR *pszPath, UINT cchPath, WCHAR *pszAppId, UINT cchAppId)
{
    IShellLinkW *pLink;
    IPersistFile *pFile;

    pszPath[0] = L'\0';
    pszAppId[0] = L'\0';
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&pLink)))
        return;

    if (SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
    {
        if (SUCCEEDED(IPersistFile_Load(pFile, pszLink, STGM_READ)) &&
            IShellLinkW_GetPath(pLink, pszPath, (int)cchPath, NULL, 0) != S_OK)
        {
            pszPath[0] = L'\0';
            GetLinkedApp(pLink, pszAppId, cchAppId);
        }
        IPersistFile_Release(pFile);
    }
    IShellLinkW_Release(pLink);
}

BOOL AppFiles_NeedHost(const WCHAR *pszWhat)
{
    WCHAR szTarget[MAX_PATH];
    WCHAR szKind[64];
    WCHAR szOpener[64];
    WCHAR szAppId[MAX_PATH];
    const WCHAR *pszKind = GetKind(pszWhat, szKind, ARRAYSIZE(szKind));
    DWORD cch = ARRAYSIZE(szOpener);

    if (pszKind == NULL)
        return FALSE;

    if (lstrcmpiW(pszKind, L".lnk") == 0)
    {
        ReadLink(pszWhat, szTarget, ARRAYSIZE(szTarget), szAppId, ARRAYSIZE(szAppId));
        if (szAppId[0] != L'\0')
            return !IsDesktopProgram(szAppId);
        pszKind = GetKind(szTarget, szKind, ARRAYSIZE(szKind));
    }
    else if (lstrcmpiW(pszKind, L".url") == 0)
    {
        GetPrivateProfileStringW(L"InternetShortcut", L"URL", L"", szTarget, ARRAYSIZE(szTarget), pszWhat);
        pszKind = GetKind(szTarget, szKind, ARRAYSIZE(szKind));
    }

    if (pszKind == NULL ||
        FAILED(AssocQueryStringW(0, ASSOC_DELEGATEEXECUTE, pszKind, NULL, szOpener, &cch)) ||
        lstrcmpiW(szOpener, c_szPackagedOpener) != 0)
        return FALSE;

    cch = ARRAYSIZE(szAppId);
    return FAILED(AssocQueryStringW(0, ASSOC_APPID, pszKind, NULL, szAppId, &cch)) || !IsDesktopProgram(szAppId);
}
