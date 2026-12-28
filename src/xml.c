/*
 * XML.C
 *   Reads XML. The DLL is loaded only when there is some.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "util.h"
#include "xml.h"

typedef HRESULT (WINAPI *PFNCREATEREADER)(REFIID riid, void **ppv, void *pMalloc);

static const IID c_iidReader =
    { 0x7279FC81, 0x709D, 0x4095, { 0xB6, 0x3D, 0x69, 0xFE, 0x4B, 0x0D, 0x90, 0x30 } };

IXmlReader *Xml_Open(IStream *pStream)
{
    static PFNCREATEREADER s_pfnCreate;
    IXmlReader *pReader = NULL;
    HMODULE hmod;

    if (s_pfnCreate == NULL)
    {
        hmod = LoadLibraryW(L"xmllite.dll");
        if (hmod == NULL)
            return NULL;
        s_pfnCreate = (PFNCREATEREADER)(void *)GetProcAddress(hmod, "CreateXmlReader");
    }

    if (s_pfnCreate == NULL || FAILED(s_pfnCreate(&c_iidReader, (void **)&pReader, NULL)))
        return NULL;

    if (FAILED(IXmlReader_SetInput(pReader, (IUnknown *)pStream)))
    {
        IXmlReader_Release(pReader);
        return NULL;
    }

    return pReader;
}

BOOL Xml_GetAttribute(IXmlReader *pReader, const WCHAR *pszName, WCHAR *pszOut, UINT cchOut)
{
    const WCHAR *psz = NULL;
    UINT cch = 0;

    pszOut[0] = L'\0';
    if (IXmlReader_MoveToAttributeByName(pReader, pszName, NULL) != S_OK)
        return TRUE;

    if (SUCCEEDED(IXmlReader_GetValue(pReader, &psz, &cch)) && psz != NULL)
        Str_Copy(pszOut, cchOut, psz);
    IXmlReader_MoveToElement(pReader);
    return cch < cchOut;
}

BOOL Xml_IsAttribute(IXmlReader *pReader, const WCHAR *pszName, const WCHAR *pszValue)
{
    WCHAR szValue[128];

    return Xml_GetAttribute(pReader, pszName, szValue, ARRAYSIZE(szValue)) && lstrcmpiW(szValue, pszValue) == 0;
}
