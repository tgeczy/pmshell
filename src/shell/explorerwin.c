/*
 * EXPLORERWIN.C
 *   Windows that Explorer opens to show a file, and what is selected in
 *   them.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "explorerwin.h"
#include "folderlist.h"
#include "itemops.h"
#include "settings.h"
#include "sysint.h"
#include "util.h"

#include <exdisp.h>
#include <shldisp.h>

#define LOOK_MS         100
#define LOOKS           20

/* Theirs closes when ours has come to the front, or what is behind both would come there in between. */
#define CLOSE_MS        1500

void ExplorerWin_OnNewWindow(HWND hwnd)
{
    WCHAR szClass[32];

    if (g_settings.fFoldersInExplorer || !g_sysint.IsShell())
        return;

    if (GetClassNameW(hwnd, szClass, ARRAYSIZE(szClass)) != 0 && lstrcmpiW(szClass, L"CabinetWClass") == 0)
        g_sysint.ReadExplorer(hwnd);
}

void ExplorerWin_OnFile(WCHAR *pszPath)
{
    Items_ShowInFolder(pszPath);
    Mem_Free(pszPath);
}

/* The window as the list of folder windows has it. */
static IWebBrowserApp *FindOnList(HWND hwnd)
{
    IWebBrowserApp *pFound = NULL;
    IShellWindows *psw;
    long c = 0;
    long i;

    if (FAILED(CoCreateInstance(&CLSID_ShellWindows, NULL, CLSCTX_LOCAL_SERVER, &IID_IShellWindows, (void **)&psw)))
        return NULL;

    IShellWindows_get_Count(psw, &c);
    for (i = 0; i < c && pFound == NULL; i++)
    {
        IWebBrowserApp *pApp;
        IDispatch *pdisp = NULL;
        SHANDLE_PTR hwndApp = 0;
        VARIANT v;

        V_VT(&v) = VT_I4;
        V_I4(&v) = i;
        if (IShellWindows_Item(psw, v, &pdisp) != S_OK || pdisp == NULL)
            continue;

        if (SUCCEEDED(IDispatch_QueryInterface(pdisp, &IID_IWebBrowserApp, (void **)&pApp)))
        {
            if (SUCCEEDED(IWebBrowserApp_get_HWND(pApp, &hwndApp)) && GetAncestor((HWND)hwndApp, GA_ROOT) == hwnd)
                pFound = pApp;
            else
                IWebBrowserApp_Release(pApp);
        }
        IDispatch_Release(pdisp);
    }

    IShellWindows_Release(psw);
    return pFound;
}

/* The full path of the first file that is selected. */
static BOOL ReadSelected(IWebBrowserApp *pApp, WCHAR *pszOut, UINT cchOut)
{
    IShellFolderViewDual *pView;
    FolderItems *pItems = NULL;
    FolderItem *pItem = NULL;
    IDispatch *pdisp = NULL;
    BSTR bstr = NULL;
    VARIANT v;

    pszOut[0] = L'\0';
    if (IWebBrowserApp_get_Document(pApp, &pdisp) != S_OK || pdisp == NULL)
        return FALSE;

    if (SUCCEEDED(IDispatch_QueryInterface(pdisp, &IID_IShellFolderViewDual, (void **)&pView)))
    {
        V_VT(&v) = VT_I4;
        V_I4(&v) = 0;
        if (IShellFolderViewDual_SelectedItems(pView, &pItems) == S_OK && pItems != NULL)
        {
            if (FolderItems_Item(pItems, v, &pItem) == S_OK && pItem != NULL)
            {
                if (FolderItem_get_Path(pItem, &bstr) == S_OK && bstr != NULL)
                    Str_Copy(pszOut, cchOut, bstr);
                SysFreeString(bstr);
                FolderItem_Release(pItem);
            }
            FolderItems_Release(pItems);
        }
        IShellFolderViewDual_Release(pView);
    }
    IDispatch_Release(pdisp);

    /* A thing without a path, in Control Panel for one, is Explorer's to show. */
    return pszOut[0] != L'\0' && !PathIsRelativeW(pszOut) && PathFileExistsW(pszOut);
}

static void Replace(IWebBrowserApp *pApp, const WCHAR *pszPath)
{
    UINT cch = (UINT)lstrlenW(pszPath) + 1;
    WCHAR *psz = (WCHAR *)Mem_Alloc(cch * sizeof(WCHAR));

    if (psz == NULL)
        return;

    Str_Copy(psz, cch, pszPath);
    if (!PostMessageW(g_hwndFrame, WM_EXPLORERFILE, 0, (LPARAM)psz))
    {
        Mem_Free(psz);
        return;
    }

    Sleep(CLOSE_MS);
    IWebBrowserApp_Quit(pApp);
}

static DWORD WINAPI ReadThread(LPVOID pv)
{
    HWND hwnd = (HWND)pv;
    IWebBrowserApp *pApp = NULL;
    WCHAR szPath[MAX_PATH];
    int i;

    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)))
        return 0;

    for (i = 0; i < LOOKS && IsWindow(hwnd); i++)
    {
        Sleep(LOOK_MS);
        if (pApp == NULL)
            pApp = FolderList_IsKept() ? FolderList_Take(hwnd) : FindOnList(hwnd);
        if (pApp != NULL && ReadSelected(pApp, szPath, ARRAYSIZE(szPath)))
        {
            Replace(pApp, szPath);
            break;
        }
    }

    if (pApp != NULL)
        IWebBrowserApp_Release(pApp);
    CoUninitialize();
    return 0;
}

void ExplorerWin_Read(HWND hwnd)
{
    DWORD idThread;
    HANDLE hThread = CreateThread(NULL, 0, ReadThread, (LPVOID)hwnd, 0, &idThread);

    if (hThread != NULL)
        CloseHandle(hThread);
}
