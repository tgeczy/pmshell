/*
 * SETCLASSIC.C
 *   The settings of the Control Panel, as the shell lists them.
 *
 *   The names the shell has for them cannot be turned back into a place:
 *   SHParseDisplayName refuses them. So the place itself is kept.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "setclassic.h"
#include "util.h"

/* More than any Windows has; a folder that never comes to an end is left. */
#define ITEMS_MAX   2000

static const WCHAR c_szAllTasks[] = L"shell:::{ED7BA470-8E54-465E-825C-99712043E01C}";

/* System.Keywords, in the form IShellFolder2 takes. */
static const SHCOLUMNID c_scidKeywords =
    { { 0xF29F85E0, 0x4FF9, 0x1068, { 0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9 } }, 5 };

static LPITEMIDLIST FindFolder(void)
{
    LPITEMIDLIST pidl = NULL;

    if (SUCCEEDED(SHParseDisplayName(c_szAllTasks, NULL, &pidl, 0, NULL)) && pidl != NULL)
        return pidl;
    if (SUCCEEDED(SHGetSpecialFolderLocation(NULL, CSIDL_CONTROLS, &pidl)))
        return pidl;
    return NULL;
}

static BOOL GetName(IShellFolder *pFolder, LPCITEMIDLIST pidl, SHGDNF uFlags, WCHAR *pszOut, UINT cchOut)
{
    STRRET sr;

    return SUCCEEDED(IShellFolder_GetDisplayNameOf(pFolder, pidl, uFlags, &sr)) &&
        SUCCEEDED(StrRetToBufW(&sr, pidl, pszOut, cchOut));
}

/* The other words, parted by semicolons; "" if there are none. Cut short, it still finds most. */
static void GetWords(IShellFolder2 *pFolder, LPCITEMIDLIST pidl, WCHAR *pszOut, UINT cchOut)
{
    VARIANT var;

    pszOut[0] = L'\0';
    if (pFolder == NULL)
        return;

    VariantInit(&var);
    if (SUCCEEDED(IShellFolder2_GetDetailsEx(pFolder, pidl, &c_scidKeywords, &var)) && var.vt == VT_BSTR &&
        var.bstrVal != NULL)
        Str_Copy(pszOut, cchOut, var.bstrVal);
    VariantClear(&var);
}

static void AddItem(SETLIST *psl, IShellFolder *pFolder, IShellFolder2 *pFolder2, LPCITEMIDLIST pidlFolder,
    LPCITEMIDLIST pidl, WCHAR *pszWords)
{
    WCHAR szName[SETTING_NAME];
    WCHAR szPath[MAX_PATH];
    LPITEMIDLIST pidlWhole;

    if (!GetName(pFolder, pidl, SHGDN_NORMAL, szName, ARRAYSIZE(szName)) ||
        !GetName(pFolder, pidl, SHGDN_FORPARSING, szPath, ARRAYSIZE(szPath)))
        return;

    pidlWhole = ILCombine(pidlFolder, pidl);
    if (pidlWhole == NULL)
        return;

    GetWords(pFolder2, pidl, pszWords, SETTING_WORDS);
    SetList_Add(psl, szName, pszWords, szPath, pidlWhole, ILGetSize(pidlWhole));
    ILFree(pidlWhole);
}

static void ReadFolder(SETLIST *psl, IShellFolder *pFolder, LPCITEMIDLIST pidlFolder)
{
    WCHAR *pszWords = Mem_Alloc(SETTING_WORDS * sizeof(WCHAR));
    IShellFolder2 *pFolder2 = NULL;
    IEnumIDList *pEnum = NULL;
    LPITEMIDLIST pidl;
    UINT i;

    if (FAILED(IShellFolder_QueryInterface(pFolder, &IID_IShellFolder2, (void **)&pFolder2)))
        pFolder2 = NULL;

    if (pszWords != NULL &&
        IShellFolder_EnumObjects(pFolder, NULL, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, &pEnum) == S_OK)
    {
        for (i = 0; i < ITEMS_MAX && IEnumIDList_Next(pEnum, 1, &pidl, NULL) == S_OK; i++)
        {
            AddItem(psl, pFolder, pFolder2, pidlFolder, pidl, pszWords);
            CoTaskMemFree(pidl);
        }
        IEnumIDList_Release(pEnum);
    }

    if (pFolder2 != NULL)
        IShellFolder2_Release(pFolder2);
    Mem_Free(pszWords);
}

void SetClassic_Read(SETLIST *psl)
{
    LPITEMIDLIST pidl = FindFolder();
    IShellFolder *pDesktop;
    IShellFolder *pFolder;

    if (pidl == NULL)
        return;

    if (SUCCEEDED(SHGetDesktopFolder(&pDesktop)))
    {
        if (SUCCEEDED(IShellFolder_BindToObject(pDesktop, pidl, NULL, &IID_IShellFolder, (void **)&pFolder)))
        {
            ReadFolder(psl, pFolder, pidl);
            IShellFolder_Release(pFolder);
        }
        IShellFolder_Release(pDesktop);
    }
    CoTaskMemFree(pidl);
}
