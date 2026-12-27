/*
 * APPS.C
 *   The "Windows Apps" group.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "apps.h"
#include "appwatch.h"
#include "settings.h"
#include "sysint.h"
#include "util.h"

/* Every program Windows knows of, as a folder of the shell. Windows 7 and older have none. */
static const WCHAR c_szFolder[] = L"shell:AppsFolder";
static const WCHAR c_szPrefix[] = L"shell:AppsFolder\\";

/* No folder can have this name, so no group of the Start Menu is ever taken for this one. */
static const WCHAR c_szRel[] = L"?Apps";

BOOL Apps_CanOpen(void)
{
    return g_sysint.HasAppHost() || (!g_sysint.IsShell() && g_sysint.HasApps());
}

void Apps_AddGroup(PMMODEL *pm)
{
    PMGROUP apps;
    PMGROUP *pg;

    if (!g_settings.fApps || !Apps_CanOpen())
        return;

    ZeroMemory(&apps, sizeof(apps));
    g_sysint.ListApps(&apps);
    Model_SortItems(&apps, 0);

    pg = apps.cItems > 0 ? Model_AddGroup(pm, c_szRel, Str_Load(IDS_APPSGROUP)) : NULL;
    if (pg == NULL)
    {
        Model_ClearItems(&apps);
        Mem_Free(apps.pItems);
        return;
    }

    pg->fApps = TRUE;
    pg->pItems = apps.pItems;
    pg->cItems = apps.cItems;
    pg->cItemsAlloc = apps.cItemsAlloc;
    Model_SortGroups(pm);
}

BOOL Apps_IsApp(const WCHAR *pszPath)
{
    return StrCmpNIW(pszPath, c_szPrefix, ARRAYSIZE(c_szPrefix) - 1) == 0;
}

BOOL Apps_OpenIfApp(const WCHAR *pszWhat)
{
    if (!Apps_IsApp(pszWhat) && !(g_sysint.HasAppHost() && g_sysint.NeedsAppHost(pszWhat)))
        return FALSE;

    AppWatch_Open(pszWhat);
    return TRUE;
}

int Apps_GetIconIndex(const WCHAR *pszPath)
{
    LPITEMIDLIST pidl;
    SHFILEINFOW sfi;

    sfi.iIcon = 0;
    if (SUCCEEDED(SHParseDisplayName(pszPath, NULL, &pidl, 0, NULL)))
    {
        if (!SHGetFileInfoW((const WCHAR *)pidl, 0, &sfi, sizeof(sfi), SHGFI_PIDL | SHGFI_SYSICONINDEX | SHGFI_LARGEICON))
            sfi.iIcon = 0;
        CoTaskMemFree(pidl);
    }

    return sfi.iIcon;
}

/* ---- What Windows says ---- */

/*
 * TRUE for "Name_0123456789abc!Entry", which is how packaged apps are
 * called: 13 characters stand for the publisher. The folder lists the
 * programs of the Start Menu as well, and those have their groups already.
 */
static BOOL IsPackaged(const WCHAR *pszId)
{
    const WCHAR *pszEntry = StrChrW(pszId, L'!');

    return pszEntry != NULL && pszEntry - pszId > 14 && pszEntry[-14] == L'_';
}

static IShellFolder *OpenFolder(void)
{
    IShellFolder *pDesktop;
    IShellFolder *pFolder = NULL;
    LPITEMIDLIST pidl;

    if (FAILED(SHParseDisplayName(c_szFolder, NULL, &pidl, 0, NULL)))
        return NULL;

    if (SUCCEEDED(SHGetDesktopFolder(&pDesktop)))
    {
        if (FAILED(IShellFolder_BindToObject(pDesktop, pidl, NULL, &IID_IShellFolder, (void **)&pFolder)))
            pFolder = NULL;
        IShellFolder_Release(pDesktop);
    }

    CoTaskMemFree(pidl);
    return pFolder;
}

static BOOL GetName(IShellFolder *pFolder, LPCITEMIDLIST pidl, SHGDNF uFlags, WCHAR *pszOut, UINT cchOut)
{
    STRRET sr;

    return SUCCEEDED(IShellFolder_GetDisplayNameOf(pFolder, pidl, uFlags, &sr)) &&
        SUCCEEDED(StrRetToBufW(&sr, pidl, pszOut, cchOut));
}

BOOL Apps_AreThere(void)
{
    IShellFolder *pFolder = OpenFolder();

    if (pFolder == NULL)
        return FALSE;

    IShellFolder_Release(pFolder);
    return TRUE;
}

void Apps_List(PMGROUP *pg)
{
    IShellFolder *pFolder = OpenFolder();
    IEnumIDList *pEnum;
    LPITEMIDLIST pidl;
    WCHAR szId[MAX_PATH];
    WCHAR szName[MAX_PATH];
    WCHAR szPath[MAX_PATH + ARRAYSIZE(c_szPrefix)];

    if (pFolder == NULL)
        return;

    if (IShellFolder_EnumObjects(pFolder, NULL, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, &pEnum) == S_OK)
    {
        while (IEnumIDList_Next(pEnum, 1, &pidl, NULL) == S_OK)
        {
            if (GetName(pFolder, pidl, SHGDN_INFOLDER | SHGDN_FORPARSING, szId, ARRAYSIZE(szId)) && IsPackaged(szId) &&
                GetName(pFolder, pidl, SHGDN_NORMAL, szName, ARRAYSIZE(szName)) && szName[0] != L'\0')
            {
                Str_Copy(szPath, ARRAYSIZE(szPath), c_szPrefix);
                Str_Cat(szPath, ARRAYSIZE(szPath), szId);
                Model_AddItem(pg, szName, szPath);
            }
            CoTaskMemFree(pidl);
        }
        IEnumIDList_Release(pEnum);
    }

    IShellFolder_Release(pFolder);
}
