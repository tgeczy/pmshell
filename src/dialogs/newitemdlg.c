/*
 * NEWITEMDLG.C
 *   "New Program Item".
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "newitemdlg.h"
#include "hotkeys.h"
#include "shortcut.h"
#include "sysint.h"
#include "twins.h"
#include "util.h"

/* Room in the path of the shortcut for ".lnk" and a little more. */
#define NAME_CCH    (MAX_PATH - 8)

static NEWITEM *s_pNew;
static HICON    s_hIcon;

/* The file filter comes from the resources with '|' where it needs a zero. */
static void LoadFilter(WCHAR *pszFilter, UINT cchFilter)
{
    WCHAR *pch;

    Str_Copy(pszFilter, cchFilter - 1, Str_Load(IDS_BROWSEFILTER));
    pszFilter[lstrlenW(pszFilter) + 1] = L'\0';

    for (pch = pszFilter; *pch != L'\0'; pch++)
    {
        if (*pch == L'|')
            *pch = L'\0';
    }
}

/* Lets the user pick a program; an empty name box takes the file's name. */
static void BrowseForProgram(HWND hwndDlg)
{
    static WCHAR s_szFile[MAX_PATH];
    WCHAR szFilter[128];
    WCHAR szName[MAX_PATH];
    OPENFILENAMEW ofn;

    LoadFilter(szFilter, ARRAYSIZE(szFilter));
    s_szFile[0] = L'\0';

    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwndDlg;
    ofn.lpstrFilter = szFilter;
    ofn.lpstrFile = s_szFile;
    ofn.nMaxFile = ARRAYSIZE(s_szFile);
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NODEREFERENCELINKS;

    if (!GetOpenFileNameW(&ofn))
        return;

    Str_Copy(szName, ARRAYSIZE(szName), s_szFile);
    PathQuoteSpacesW(s_szFile);
    SetDlgItemTextW(hwndDlg, IDC_COMMAND, s_szFile);

    if (GetWindowTextLengthW(GetDlgItem(hwndDlg, IDC_NAME)) == 0)
    {
        PathStripPathW(szName);
        PathRemoveExtensionW(szName);
        SetDlgItemTextW(hwndDlg, IDC_NAME, szName);
    }
}

/* ---- The icon ---- */

static void ReadCommand(HWND hwndDlg, WCHAR *pszCommand)
{
    GetDlgItemTextW(hwndDlg, IDC_COMMAND, pszCommand, NEWITEM_COMMAND_CCH);
    StrTrimW(pszCommand, L" \t");
}

/* The one that was chosen, or that of the program; there is none for a command line that leads nowhere yet. */
static void ShowIcon(HWND hwndDlg)
{
    WCHAR szFile[MAX_PATH];
    SHFILEINFOW sfi;
    HICON hOld = s_hIcon;

    s_hIcon = NULL;
    if (s_pNew->szIconFile[0] != L'\0')
    {
        ExpandEnvironmentStringsW(s_pNew->szIconFile, szFile, ARRAYSIZE(szFile));
        ExtractIconExW(szFile, s_pNew->iIcon, &s_hIcon, NULL, 1);
    }
    else
    {
        ReadCommand(hwndDlg, s_pNew->szCommand);
        Shortcut_FindProgram(s_pNew->szCommand, szFile, ARRAYSIZE(szFile));
        if (szFile[0] != L'\0' && !PathIsRelativeW(szFile) && !PathIsNetworkPathW(szFile) &&
            SHGetFileInfoW(szFile, 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON))
            s_hIcon = sfi.hIcon;
    }

    SendDlgItemMessageW(hwndDlg, IDC_ITEMICON, STM_SETICON, (WPARAM)s_hIcon, 0);
    if (hOld != NULL)
        DestroyIcon(hOld);
}

static void ChooseIcon(HWND hwndDlg)
{
    WCHAR szFile[MAX_PATH];
    int iIcon = s_pNew->iIcon;

    Str_Copy(szFile, ARRAYSIZE(szFile), s_pNew->szIconFile);
    if (szFile[0] == L'\0')
    {
        ReadCommand(hwndDlg, s_pNew->szCommand);
        Shortcut_FindProgram(s_pNew->szCommand, szFile, ARRAYSIZE(szFile));
    }

    /* With nothing to begin from, the icons of Windows. */
    if (szFile[0] == L'\0')
        Str_Copy(szFile, ARRAYSIZE(szFile), L"%SystemRoot%\\system32\\shell32.dll");

    if (!g_sysint.PickIcon(hwndDlg, szFile, &iIcon))
        return;
    Str_Copy(s_pNew->szIconFile, ARRAYSIZE(s_pNew->szIconFile), szFile);
    s_pNew->iIcon = iIcon;
    ShowIcon(hwndDlg);
}

/* ---- OK ---- */

static BOOL Refuse(HWND hwndDlg, int idControl)
{
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndDlg, idControl), TRUE);
    return FALSE;
}

/* Two with the same key never work: the first one has it. Says who that is, as far as Windows lets us know. */
static BOOL IsKeyFree(HWND hwndDlg, WORD wKey)
{
    BYTE fHeld = HIBYTE(wKey);
    UINT fModifiers = (fHeld & HOTKEYF_SHIFT ? MOD_SHIFT : 0u) | (fHeld & HOTKEYF_CONTROL ? MOD_CONTROL : 0u) |
        (fHeld & HOTKEYF_ALT ? MOD_ALT : 0u);
    TWIN twin;

    if (wKey == 0)
        return TRUE;

    if (Twins_FindKey(wKey, &twin))
    {
        Msg_Show(hwndDlg, IDS_KEYOFITEM, twin.szItem, twin.szGroup, MB_OK | MB_ICONINFORMATION);
        return FALSE;
    }

    if (g_sysint.TakeHotKey(HOTKEY_TRY, fModifiers, LOBYTE(wKey), TRUE))
    {
        g_sysint.TakeHotKey(HOTKEY_TRY, fModifiers, LOBYTE(wKey), FALSE);
        return TRUE;
    }

    Msg_Show(hwndDlg, IDS_KEYTAKEN, NULL, NULL, MB_OK | MB_ICONINFORMATION);
    return FALSE;
}

/* A program that a group has already: says which, and asks. */
static BOOL MayBeTwin(HWND hwndDlg)
{
    WCHAR szProgram[MAX_PATH];
    const WCHAR *pszArgs = Shortcut_FindProgram(s_pNew->szCommand, szProgram, ARRAYSIZE(szProgram));
    TWINS *pTwins = Twins_Read();
    BOOL fMay;
    TWIN twin;

    fMay = !Twins_FindProgram(pTwins, szProgram, pszArgs, &twin) ||
        Msg_Show(hwndDlg, IDS_TWIN, twin.szItem, twin.szGroup, MB_OKCANCEL | MB_ICONQUESTION) == IDOK;
    Twins_Free(pTwins);
    return fMay;
}

/* FALSE if something is not right yet; the user has been told, and is on it. */
static BOOL Read(HWND hwndDlg)
{
    GetDlgItemTextW(hwndDlg, IDC_NAME, s_pNew->szName, NAME_CCH);
    if (!Path_IsValidName(s_pNew->szName))
    {
        Msg_Show(hwndDlg, IDS_BADNAME, NULL, NULL, MB_OK | MB_ICONWARNING);
        return Refuse(hwndDlg, IDC_NAME);
    }

    ReadCommand(hwndDlg, s_pNew->szCommand);
    if (s_pNew->szCommand[0] == L'\0')
    {
        Msg_Show(hwndDlg, IDS_NOCOMMAND, NULL, NULL, MB_OK | MB_ICONWARNING);
        return Refuse(hwndDlg, IDC_COMMAND);
    }

    GetDlgItemTextW(hwndDlg, IDC_WORKFOLDER, s_pNew->szFolder, ARRAYSIZE(s_pNew->szFolder));
    StrTrimW(s_pNew->szFolder, L" \t");
    PathUnquoteSpacesW(s_pNew->szFolder);

    s_pNew->wKey = LOWORD(SendDlgItemMessageW(hwndDlg, IDC_ITEMKEY, HKM_GETHOTKEY, 0, 0));
    if (!IsKeyFree(hwndDlg, s_pNew->wKey))
        return Refuse(hwndDlg, IDC_ITEMKEY);

    s_pNew->fMinimized = IsDlgButtonChecked(hwndDlg, IDC_RUNMINIMIZED) == BST_CHECKED;
    return MayBeTwin(hwndDlg) || Refuse(hwndDlg, IDC_COMMAND);
}

static INT_PTR CALLBACK NewItemDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        SendDlgItemMessageW(hwndDlg, IDC_NAME, EM_LIMITTEXT, NAME_CCH - 1, 0);
        SendDlgItemMessageW(hwndDlg, IDC_COMMAND, EM_LIMITTEXT, NEWITEM_COMMAND_CCH - 1, 0);
        SendDlgItemMessageW(hwndDlg, IDC_WORKFOLDER, EM_LIMITTEXT, MAX_PATH - 1, 0);

        /* A letter by itself becomes Ctrl+Alt with it, as in the properties that Windows shows. */
        SendDlgItemMessageW(hwndDlg, IDC_ITEMKEY, HKM_SETRULES, HKCOMB_NONE | HKCOMB_S,
            MAKELPARAM(HOTKEYF_CONTROL | HOTKEYF_ALT, 0));
        return TRUE;

    case WM_DESTROY:
        if (s_hIcon != NULL)
            DestroyIcon(s_hIcon);
        s_hIcon = NULL;
        break;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_BROWSE:
            BrowseForProgram(hwndDlg);
            ShowIcon(hwndDlg);
            return TRUE;

        case IDC_COMMAND:
            if (HIWORD(wParam) == EN_KILLFOCUS)
                ShowIcon(hwndDlg);
            break;

        case IDC_CHANGEICON:
            ChooseIcon(hwndDlg);
            return TRUE;

        case IDOK:
            if (Read(hwndDlg))
                EndDialog(hwndDlg, TRUE);
            return TRUE;

        case IDCANCEL:
            EndDialog(hwndDlg, FALSE);
            return TRUE;
        }
        break;
    }

    return FALSE;
}

BOOL NewItemDlg_Show(HWND hwndOwner, NEWITEM *pNew)
{
    ZeroMemory(pNew, sizeof(*pNew));
    s_pNew = pNew;
    return DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_NEWITEM), hwndOwner, NewItemDlgProc, 0) == TRUE;
}
