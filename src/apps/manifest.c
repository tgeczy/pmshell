/*
 * MANIFEST.C
 *   What the manifest of a packaged app says.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "manifest.h"
#include "util.h"
#include "xml.h"

#define NAMES_CCH   2048

/* Windows 8.1 and later. */
typedef LONG (WINAPI *PFNGETPACKAGES)(const WCHAR *pszFamily, UINT32 *pcPackages, WCHAR **ppszNames,
    UINT32 *pcchBuffer, WCHAR *pszBuffer);
typedef LONG (WINAPI *PFNGETPATH)(const WCHAR *pszPackage, UINT32 *pcchPath, WCHAR *pszPath);

/* Of the family "Name_0123456789abc" the user has one, or one for each kind of processor. */
static BOOL GetFolder(const WCHAR *pszFamily, WCHAR *pszOut, UINT32 cchOut)
{
    HMODULE hKernel = GetModuleHandleW(L"kernel32.dll");
    PFNGETPACKAGES pfnGetPackages = (PFNGETPACKAGES)(void *)GetProcAddress(hKernel, "GetPackagesByPackageFamily");
    PFNGETPATH pfnGetPath = (PFNGETPATH)(void *)GetProcAddress(hKernel, "GetPackagePathByFullName");
    WCHAR *apszNames[8];
    WCHAR *pszBuffer;
    UINT32 cPackages = ARRAYSIZE(apszNames);
    UINT32 cchBuffer = NAMES_CCH;
    BOOL fGot;

    if (pfnGetPackages == NULL || pfnGetPath == NULL)
        return FALSE;

    pszBuffer = Mem_Alloc(NAMES_CCH * sizeof(WCHAR));
    if (pszBuffer == NULL)
        return FALSE;

    fGot = pfnGetPackages(pszFamily, &cPackages, apszNames, &cchBuffer, pszBuffer) == ERROR_SUCCESS &&
        cPackages > 0 && pfnGetPath(apszNames[0], &cchOut, pszOut) == ERROR_SUCCESS;
    Mem_Free(pszBuffer);
    return fGot;
}

/* A package may have several apps, and each its own class. */
static BOOL FindClass(IXmlReader *pReader, const WCHAR *pszEntry, CLSID *pclsid)
{
    WCHAR szClass[40];
    WCHAR szBraced[44];
    const WCHAR *pszName;
    XmlNodeType nType;
    BOOL fInApp = FALSE;

    while (IXmlReader_Read(pReader, &nType) == S_OK)
    {
        if (nType != XmlNodeType_Element || FAILED(IXmlReader_GetLocalName(pReader, &pszName, NULL)))
            continue;

        if (lstrcmpW(pszName, L"Application") == 0)
        {
            fInApp = Xml_IsAttribute(pReader, L"Id", pszEntry);
        }
        else if (fInApp && lstrcmpW(pszName, L"ToastNotificationActivation") == 0)
        {
            Xml_GetAttribute(pReader, L"ToastActivatorCLSID", szClass, ARRAYSIZE(szClass));
            wnsprintfW(szBraced, ARRAYSIZE(szBraced), szClass[0] == L'{' ? L"%s" : L"{%s}", szClass);
            return SUCCEEDED(CLSIDFromString(szBraced, pclsid));
        }
    }

    return FALSE;
}

BOOL Manifest_GetToastClass(const WCHAR *pszApp, CLSID *pclsid)
{
    const WCHAR *pszEntry = StrChrW(pszApp, L'!');
    WCHAR szFamily[MAX_PATH];
    WCHAR szPath[MAX_PATH];
    IStream *pStream;
    IXmlReader *pReader;
    BOOL fFound = FALSE;

    if (pszEntry == NULL || pszEntry - pszApp >= MAX_PATH)
        return FALSE;

    Str_Copy(szFamily, (UINT)(pszEntry - pszApp) + 1, pszApp);
    if (!GetFolder(szFamily, szPath, ARRAYSIZE(szPath)))
        return FALSE;

    Str_Cat(szPath, ARRAYSIZE(szPath), L"\\AppxManifest.xml");
    if (FAILED(SHCreateStreamOnFileW(szPath, STGM_READ | STGM_SHARE_DENY_NONE, &pStream)))
        return FALSE;

    pReader = Xml_Open(pStream);
    if (pReader != NULL)
    {
        fFound = FindClass(pReader, pszEntry + 1, pclsid);
        IXmlReader_Release(pReader);
    }

    IStream_Release(pStream);
    return fFound;
}
