/*
 * ITEMICONS.C
 *   The pictures of the items, in the size that is chosen on F3.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "itemicons.h"
#include "apps.h"
#include "dpi.h"
#include "settings.h"
#include "util.h"

#define NEAR_PART   16      /* a list that is off by less than a sixteenth has the size */
#define GROW_BY     8

/* One of the two lists that every Windows has: SHGFI_SMALLICON or SHGFI_LARGEICON. */
static HIMAGELIST GetCommonList(UINT uSize)
{
    SHFILEINFOW sfi;

    return (HIMAGELIST)SHGetFileInfoW(L".lnk", FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi),
        SHGFI_SYSICONINDEX | uSize | SHGFI_USEFILEATTRIBUTES);
}

/* The one half as large again, from Windows XP on. XP has the function by number alone; on 2000 that is another. */
static HIMAGELIST GetLargerList(void)
{
    typedef HRESULT (WINAPI *GETIMAGELIST)(int iList, REFIID riid, void **ppv);
    static const GUID c_iidImageList =
        { 0x46EB5926, 0x582E, 0x4017, { 0x9F, 0xDF, 0xE8, 0x99, 0x8D, 0xAA, 0x09, 0x50 } };
    static HIMAGELIST s_himl;
    static BOOL s_fAsked;
    HMODULE hShell = GetModuleHandleW(L"shell32.dll");
    GETIMAGELIST pfn;
    void *pv = NULL;

    if (s_fAsked)
        return s_himl;
    s_fAsked = TRUE;

    pfn = (GETIMAGELIST)(void *)GetProcAddress(hShell, "SHGetImageList");
    if (pfn == NULL && Windows_IsAtLeast(5, 1))
        pfn = (GETIMAGELIST)(void *)GetProcAddress(hShell, MAKEINTRESOURCEA(727));

    /* It is Windows' own and stays as long as the program does, so nobody gives it back. */
    if (pfn != NULL && SUCCEEDED(pfn(2 /* SHIL_EXTRALARGE */, &c_iidImageList, &pv)))
        s_himl = (HIMAGELIST)pv;
    return s_himl;
}

static int GetWidth(HIMAGELIST himl)
{
    int cx = 0, cy = 0;

    return himl != NULL && ImageList_GetIconSize(himl, &cx, &cy) ? cx : 0;
}

int ItemIcons_GetSize(void)
{
    /* The user can have set Windows to another size than it has by itself. */
    int cxNormal = GetWidth(GetCommonList(SHGFI_LARGEICON));

    if (cxNormal == 0)
        cxNormal = GetSystemMetrics(SM_CXICON);

    switch (g_settings.nIconSize)
    {
    case ICONSIZE_SMALL:
        return Dpi_Metric(SM_CXSMICON);
    case ICONSIZE_LARGE:
        return Dpi_Metric(SM_CXICON) * 3 / 2;
    case ICONSIZE_HUGE:
        return Dpi_Metric(SM_CXICON) * 2;
    }
    return Dpi_Scale(cxNormal);
}

HIMAGELIST ItemIcons_Open(UINT cItems, BOOL *pfOwn)
{
    int cx = ItemIcons_GetSize();
    HIMAGELIST ahiml[3], himlOwn;
    UINT i;

    *pfOwn = FALSE;
    ahiml[0] = GetCommonList(SHGFI_LARGEICON);
    ahiml[1] = GetCommonList(SHGFI_SMALLICON);
    ahiml[2] = GetLargerList();
    for (i = 0; i < ARRAYSIZE(ahiml); i++)
    {
        int cxOff = GetWidth(ahiml[i]) - cx;

        if (ahiml[i] != NULL && cxOff <= cx / NEAR_PART && cxOff >= -(cx / NEAR_PART))
            return ahiml[i];
    }

    himlOwn = ImageList_Create(cx, cx, ILC_COLOR32 | ILC_MASK, (int)max(1, cItems), GROW_BY);
    *pfOwn = himlOwn != NULL;
    return himlOwn != NULL ? himlOwn : ahiml[0];
}

/* ---- One picture ---- */

/* IExtractIconW. The header of MinGW leaves out its first three functions, and a call would reach the wrong one. */
typedef struct ICONSOURCE ICONSOURCE;
typedef struct ICONSOURCEVTBL {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICONSOURCE *pThis, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(ICONSOURCE *pThis);
    ULONG   (STDMETHODCALLTYPE *Release)(ICONSOURCE *pThis);
    HRESULT (STDMETHODCALLTYPE *GetIconLocation)(ICONSOURCE *pThis, UINT uFlags, WCHAR *pszFile, UINT cchFile,
        int *piIcon, UINT *puFlags);
    HRESULT (STDMETHODCALLTYPE *Extract)(ICONSOURCE *pThis, const WCHAR *pszFile, UINT iIcon, HICON *phLarge,
        HICON *phSmall, UINT uSizes);
} ICONSOURCEVTBL;
struct ICONSOURCE { const ICONSOURCEVTBL *pVtbl; };

static int GetCommonIndex(const WCHAR *pszPath)
{
    SHFILEINFOW sfi;

    /* What has a name of Windows' own in place of a path. */
    if (Apps_IsApp(pszPath) || pszPath[0] == L':')
        return Apps_GetIconIndex(pszPath);

    if (!SHGetFileInfoW(pszPath, 0, &sfi, sizeof(sfi), SHGFI_SYSICONINDEX | SHGFI_LARGEICON))
        return 0;

    return sfi.iIcon;
}

/* Out of the file it is in, where there may be a picture of this very size. */
static HICON LoadFrom(ICONSOURCE *pSource, int cx)
{
    WCHAR szFile[MAX_PATH] = L"";
    HICON hIcon = NULL, hSmall = NULL;
    UINT uFlags = 0;
    int iIcon = 0;
    HRESULT hr;

    if (pSource->pVtbl->GetIconLocation(pSource, 0, szFile, ARRAYSIZE(szFile), &iIcon, &uFlags) != S_OK)
        return NULL;
    szFile[ARRAYSIZE(szFile) - 1] = L'\0';

    hr = pSource->pVtbl->Extract(pSource, szFile, (UINT)iIcon, &hIcon, &hSmall,
        (UINT)MAKELONG(cx, GetSystemMetrics(SM_CXSMICON)));
    if (FAILED(hr))
        return NULL;
    if (hSmall != NULL)
        DestroyIcon(hSmall);

    /* It may leave that to us. */
    if (hIcon == NULL && !(uFlags & GIL_NOTFILENAME) &&
        PrivateExtractIconsW(szFile, iIcon, cx, cx, &hIcon, NULL, 1, 0) != 1)
        hIcon = NULL;
    return hIcon;
}

static HICON Load(const WCHAR *pszPath, int cx)
{
    IShellFolder *pFolder;
    ICONSOURCE *pSource;
    LPITEMIDLIST pidl;
    LPCITEMIDLIST pidlLast;
    HICON hIcon = NULL;

    if (FAILED(SHParseDisplayName(pszPath, NULL, &pidl, 0, NULL)))
        return NULL;

    if (SUCCEEDED(SHBindToParent(pidl, &IID_IShellFolder, (void **)&pFolder, &pidlLast)))
    {
        if (SUCCEEDED(IShellFolder_GetUIObjectOf(pFolder, NULL, 1, &pidlLast, &IID_IExtractIconW, NULL,
            (void **)&pSource)))
        {
            hIcon = LoadFrom(pSource, cx);
            pSource->pVtbl->Release(pSource);
        }
        IShellFolder_Release(pFolder);
    }
    CoTaskMemFree(pidl);
    return hIcon;
}

int ItemIcons_GetIndex(HIMAGELIST himlOwn, const WCHAR *pszPath)
{
    HIMAGELIST himlFrom;
    HICON hIcon;
    int iAdded;

    if (himlOwn == NULL)
        return GetCommonIndex(pszPath);

    hIcon = Load(pszPath, GetWidth(himlOwn));
    if (hIcon == NULL)
    {
        /* Then the largest that Windows has of it, made to fit. */
        himlFrom = GetLargerList();
        if (himlFrom == NULL)
            himlFrom = GetCommonList(SHGFI_LARGEICON);
        hIcon = ImageList_GetIcon(himlFrom, GetCommonIndex(pszPath), ILD_TRANSPARENT);
    }
    if (hIcon == NULL)
        return I_IMAGENONE;

    iAdded = ImageList_AddIcon(himlOwn, hIcon);
    DestroyIcon(hIcon);
    return iAdded >= 0 ? iAdded : I_IMAGENONE;
}
