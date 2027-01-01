/*
 * WIZARD.C
 *   What the pages of a wizard share.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "wizard.h"
#include "util.h"

#define PAGES_MOST  12
#define PICTURE_DLU 64      /* as wide as the control in the dialogs */

static HICON s_hIcon;       /* of the wizard that is open; there is one at a time */
static HFONT s_hBold;
static UINT s_idiPicture;

static WNDPROC s_pfnText;

/*
 * A field of several lines takes Enter, Escape and Tab for itself, and its
 * parent is the page, which has no buttons. So it says that it wants only
 * the arrow keys, and the wizard goes on with Enter as on the other pages.
 */
static LRESULT CALLBACK TextProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_GETDLGCODE)
        return DLGC_WANTARROWS;
    return CallWindowProcW(s_pfnText, hwnd, uMsg, wParam, lParam);
}

void Wizard_InitPage(HWND hwndPage, LPARAM lParam)
{
    HWND hwndPicture = GetDlgItem(hwndPage, IDC_WIZ_PICTURE);
    LOGFONTW lf;
    RECT rc;

    SetWindowLongPtrW(hwndPage, GWLP_USERDATA, ((const PROPSHEETPAGEW *)lParam)->lParam);

    /* The place for it grows with the font, and so with the screen. */
    if (s_hIcon == NULL && hwndPicture != NULL)
    {
        SetRect(&rc, 0, 0, PICTURE_DLU, PICTURE_DLU);
        MapDialogRect(hwndPage, &rc);
        s_hIcon = LoadImageW(g_hInst, MAKEINTRESOURCEW(s_idiPicture), IMAGE_ICON, rc.right, rc.right, LR_DEFAULTCOLOR);
    }
    if (hwndPicture != NULL)
        SendMessageW(hwndPicture, STM_SETICON, (WPARAM)s_hIcon, 0);

    if (s_hBold == NULL && GetObjectW((HFONT)SendMessageW(hwndPage, WM_GETFONT, 0, 0), sizeof(lf), &lf) != 0)
    {
        lf.lfWeight = FW_BOLD;
        s_hBold = CreateFontIndirectW(&lf);
    }
    if (s_hBold != NULL)
        SendDlgItemMessageW(hwndPage, IDC_WIZ_HEAD, WM_SETFONT, (WPARAM)s_hBold, FALSE);

    if (GetDlgItem(hwndPage, IDC_WIZ_TEXT) != NULL)
        s_pfnText = (WNDPROC)SetWindowLongPtrW(GetDlgItem(hwndPage, IDC_WIZ_TEXT), GWLP_WNDPROC, (LONG_PTR)TextProc);
}

UINT Wizard_IdOf(HWND hwndPage)
{
    return (UINT)GetWindowLongPtrW(hwndPage, GWLP_USERDATA);
}

BOOL Wizard_GoTo(HWND hwndPage, UINT idPage)
{
    SetWindowLongPtrW(hwndPage, DWLP_MSGRESULT, (LONG_PTR)idPage);
    return TRUE;
}

BOOL Wizard_Go(HWND hwndPage)
{
    return Wizard_GoTo(hwndPage, 0);
}

BOOL Wizard_Stay(HWND hwndPage)
{
    SetWindowLongPtrW(hwndPage, DWLP_MSGRESULT, -1);
    return TRUE;
}

void Wizard_SetText(HWND hwndPage, const WCHAR *psz)
{
    SetDlgItemTextW(hwndPage, IDC_WIZ_TEXT, psz);
    SendDlgItemMessageW(hwndPage, IDC_WIZ_TEXT, EM_SETSEL, 0, 0);
}

void Wizard_Show(HWND hwndOwner, const WIZARD *pw)
{
    HPROPSHEETPAGE ahPages[PAGES_MOST];
    PROPSHEETPAGEW page;
    PROPSHEETHEADERW head;
    WCHAR szTitle[128];
    UINT i;

    if (s_idiPicture != 0 || pw->cPages > PAGES_MOST)
        return;
    s_idiPicture = pw->idiPicture;

    Str_Copy(szTitle, ARRAYSIZE(szTitle), Str_Load(pw->idsTitle));

    /* One by one: in an array Windows goes from page to page by dwSize, and that is the size of Windows 2000's here. */
    ZeroMemory(&page, sizeof(page));
    page.dwSize = PROPSHEETPAGEW_V1_SIZE;
    page.dwFlags = PSP_USETITLE;
    page.hInstance = g_hInst;
    page.pszTitle = szTitle;
    page.pfnDlgProc = pw->pfnPage;
    for (i = 0; i < pw->cPages; i++)
    {
        page.pszTemplate = MAKEINTRESOURCEW(pw->pidPages[i]);
        page.lParam = (LPARAM)pw->pidPages[i];
        ahPages[i] = CreatePropertySheetPageW(&page);
        if (ahPages[i] == NULL)
            break;
    }

    ZeroMemory(&head, sizeof(head));
    head.dwSize = PROPSHEETHEADERW_V1_SIZE;
    head.dwFlags = PSH_WIZARD | PSH_NOAPPLYNOW;
    head.hwndParent = hwndOwner;
    head.hInstance = g_hInst;
    head.nPages = pw->cPages;
    head.phpage = ahPages;
    if (i == pw->cPages)
        PropertySheetW(&head);
    else
        while (i > 0)
            DestroyPropertySheetPage(ahPages[--i]);

    if (s_hIcon != NULL)
        DestroyIcon(s_hIcon);
    if (s_hBold != NULL)
        DeleteObject(s_hBold);
    s_hIcon = NULL;
    s_hBold = NULL;
    s_idiPicture = 0;
}
