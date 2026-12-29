/*
 * RUNDLG.C
 *   The Run dialog of Windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include <shlobj.h>
#include "rundlg.h"
#include "apps.h"
#include "sysint.h"
#include "util.h"

#define COMMAND_CCH             1024

/* Exported by number only, the same from Windows 95 to 11. */
#define SHELL32_RUNFILEDLG      61
#define RFF_CALCDIRECTORY       0x0004

/* What it says before it opens something, and the answer that keeps it from doing so. */
#define RFN_EXECUTE             ((UINT)-510)
#define RF_CANCEL               1

typedef struct NMRUNFILEDLG {
    NMHDR   hdr;
    LPCWSTR pszFile;
    LPCWSTR pszDirectory;
    int     nShow;
} NMRUNFILEDLG;

typedef void (WINAPI *RUNFILEDLGPROC)(HWND hwndOwner, HICON hIcon, LPCWSTR pszDirectory,
    LPCWSTR pszTitle, LPCWSTR pszDescription, DWORD dwFlags);

static const WCHAR c_szOwnerClass[] = L"PMShellRunOwner";

BOOL RunDlg_OnNotify(LPARAM lParam, LRESULT *plResult)
{
    static WCHAR s_szWhat[COMMAND_CCH];
    const NMRUNFILEDLG *pnm = (const NMRUNFILEDLG *)lParam;

    if (pnm->hdr.code != RFN_EXECUTE || pnm->pszFile == NULL)
        return FALSE;

    /* With something after it, it is a program that is given a file. */
    if (Path_SplitCommand(pnm->pszFile, s_szWhat, ARRAYSIZE(s_szWhat))[0] != L'\0' ||
        !Apps_OpenIfApp(s_szWhat))
        return FALSE;

    *plResult = RF_CANCEL;
    return TRUE;
}

static LRESULT CALLBACK OwnerProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    LRESULT lResult;

    if (uMsg == WM_NOTIFY && RunDlg_OnNotify(lParam, &lResult))
        return lResult;

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

/* Never seen: without an owner the dialog has nobody to tell. */
static HWND CreateOwner(void)
{
    WNDCLASSW wc;

    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = OwnerProc;
    wc.hInstance = g_hInst;
    wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_APP));
    wc.lpszClassName = c_szOwnerClass;
    RegisterClassW(&wc);    /* the second time it is there already */

    return CreateWindowExW(WS_EX_TOOLWINDOW, c_szOwnerClass, NULL, WS_POPUP, 0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
}

static HWND s_hwndOwner;    /* of the dialog that is open */

/* As with Explorer there is one at most: held down, Windows+R would open one after the other. */
static BOOL GoToOpenOne(void)
{
    HWND hwndDlg;

    if (s_hwndOwner == NULL)
        return FALSE;

    hwndDlg = GetLastActivePopup(s_hwndOwner);
    if (hwndDlg != s_hwndOwner && IsWindowVisible(hwndDlg) && g_sysint.GetFront() != hwndDlg)
        g_sysint.SwitchTo(hwndDlg);
    return TRUE;
}

/* It starts from the user's own folder, as Explorer's does: a folder there is found by its name alone, before a command. */
void RunDlg_Show(HWND hwndOwner)
{
    WCHAR szFolder[MAX_PATH];
    HMODULE hShell32;
    RUNFILEDLGPROC pfnRunFileDlg;
    HWND hwndOwn;

    if (GoToOpenOne() || (hShell32 = LoadLibraryW(L"shell32.dll")) == NULL)
        return;

    hwndOwn = hwndOwner == NULL ? CreateOwner() : NULL;

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, szFolder)))
        szFolder[0] = L'\0';

    pfnRunFileDlg = (RUNFILEDLGPROC)(void *)GetProcAddress(hShell32, MAKEINTRESOURCEA(SHELL32_RUNFILEDLG));
    if (pfnRunFileDlg != NULL)
    {
        s_hwndOwner = hwndOwner != NULL ? hwndOwner : hwndOwn;
        pfnRunFileDlg(s_hwndOwner, NULL, szFolder[0] != L'\0' ? szFolder : NULL, NULL, NULL, RFF_CALCDIRECTORY);
        s_hwndOwner = NULL;
    }

    if (hwndOwn != NULL)
        DestroyWindow(hwndOwn);
    FreeLibrary(hShell32);
}
