/*
 * FLATBUTTON.C
 *   A button that looks like one of a toolbar.
 *
 *   Drawn by the theme of Windows as a toolbar draws its own, and without a
 *   theme with the thin edge of a flat toolbar. The theme is asked for by
 *   name: Windows 2000 has none.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "flatbutton.h"
#include "util.h"

#define WORD_GAP        4       /* between the picture and the word */

/* Of a button of a toolbar, in every theme. */
#define PART_BUTTON     1
#define STATE_NORMAL    1
#define STATE_HOT       2
#define STATE_PRESSED   3

typedef HANDLE  (WINAPI *OPENTHEME)(HWND hwnd, LPCWSTR pszClass);
typedef HRESULT (WINAPI *CLOSETHEME)(HANDLE hTheme);
typedef HRESULT (WINAPI *DRAWBACK)(HANDLE hTheme, HDC hdc, int nPart, int nState, const RECT *prc, const RECT *prcClip);
typedef HRESULT (WINAPI *DRAWTEXT)(HANDLE hTheme, HDC hdc, int nPart, int nState, LPCWSTR psz, int cch,
    DWORD fText, DWORD fMore, const RECT *prc);

typedef struct FLATBUTTON {
    WNDPROC pfnButton;
    UINT    idIcon;
    HICON   hIcon;
    int     cxIcon;
    BOOL    fMouse;             /* the mouse is on it */
} FLATBUTTON;

static FLATBUTTON *Get(HWND hwnd)
{
    return (FLATBUTTON *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
}

static LRESULT CALLBACK FlatProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    FLATBUTTON *pfb = Get(hwnd);
    WNDPROC pfnButton = pfb->pfnButton;
    TRACKMOUSEEVENT tme;

    switch (uMsg)
    {
    case WM_MOUSEMOVE:
        if (pfb->fMouse)
            break;
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd;
        tme.dwHoverTime = 0;
        pfb->fMouse = TrackMouseEvent(&tme);
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case WM_MOUSELEAVE:
        pfb->fMouse = FALSE;
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case WM_THEMECHANGED:
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case WM_NCDESTROY:
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)pfnButton);
        if (pfb->hIcon != NULL)
            DestroyIcon(pfb->hIcon);
        Mem_Free(pfb);
        break;
    }

    return CallWindowProcW(pfnButton, hwnd, uMsg, wParam, lParam);
}

HWND FlatButton_Create(HWND hwndParent, UINT id, const WCHAR *pszWord, UINT idIcon)
{
    FLATBUTTON *pfb = Mem_Alloc(sizeof(*pfb));
    HWND hwnd;

    if (pfb == NULL)
        return NULL;

    hwnd = CreateWindowExW(0, L"BUTTON", pszWord, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        0, 0, 0, 0, hwndParent, (HMENU)(UINT_PTR)id, g_hInst, NULL);
    if (hwnd == NULL)
    {
        Mem_Free(pfb);
        return NULL;
    }

    pfb->idIcon = idIcon;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)pfb);
    pfb->pfnButton = (WNDPROC)SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)FlatProc);
    return hwnd;
}

void FlatButton_SetPictureSize(HWND hwndButton, int cx)
{
    FLATBUTTON *pfb = Get(hwndButton);

    if (pfb->hIcon != NULL)
        DestroyIcon(pfb->hIcon);
    pfb->cxIcon = cx;
    pfb->hIcon = LoadImageW(g_hInst, MAKEINTRESOURCEW(pfb->idIcon), IMAGE_ICON, cx, cx, 0);
    InvalidateRect(hwndButton, NULL, FALSE);
}

static void DrawWord(HDC hdc, const WCHAR *pszWord, RECT *prc)
{
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, GetSysColor(COLOR_BTNTEXT));
    DrawTextW(hdc, pszWord, -1, prc, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
}

void FlatButton_Draw(const DRAWITEMSTRUCT *pdis)
{
    const FLATBUTTON *pfb = Get(pdis->hwndItem);
    HMODULE hmodTheme = GetModuleHandleW(L"uxtheme.dll");
    OPENTHEME pfnOpen = hmodTheme ? (OPENTHEME)(void *)GetProcAddress(hmodTheme, "OpenThemeData") : NULL;
    HANDLE hTheme = pfnOpen ? pfnOpen(pdis->hwndItem, L"TOOLBAR") : NULL;
    BOOL fPressed = (pdis->itemState & ODS_SELECTED) != 0;
    int nState = fPressed ? STATE_PRESSED : pfb->fMouse || (pdis->itemState & ODS_FOCUS) ? STATE_HOT : STATE_NORMAL;
    HDC hdc = pdis->hDC;
    RECT rc = pdis->rcItem;
    WCHAR szWord[64];
    int nMargin = (rc.bottom - pfb->cxIcon) / 2;
    int nMoved = 0;

    FillRect(hdc, &rc, GetSysColorBrush(COLOR_BTNFACE));
    if (hTheme != NULL)
    {
        ((DRAWBACK)(void *)GetProcAddress(hmodTheme, "DrawThemeBackground"))(hTheme, hdc, PART_BUTTON, nState, &rc, NULL);
    }
    else if (nState != STATE_NORMAL)
    {
        DrawEdge(hdc, &rc, fPressed ? BDR_SUNKENOUTER : BDR_RAISEDINNER, BF_RECT);
        nMoved = fPressed;
    }

    DrawIconEx(hdc, nMargin + nMoved, nMargin + nMoved, pfb->hIcon, pfb->cxIcon, pfb->cxIcon, 0, NULL, DI_NORMAL);

    if (rc.right > rc.bottom)
    {
        GetWindowTextW(pdis->hwndItem, szWord, ARRAYSIZE(szWord));
        OffsetRect(&rc, nMoved, nMoved);
        rc.left += nMargin + pfb->cxIcon + WORD_GAP;
        if (hTheme != NULL)
            ((DRAWTEXT)(void *)GetProcAddress(hmodTheme, "DrawThemeText"))(hTheme, hdc, PART_BUTTON, nState, szWord, -1,
                DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX, 0, &rc);
        else
            DrawWord(hdc, szWord, &rc);
    }

    if (hTheme != NULL)
        ((CLOSETHEME)(void *)GetProcAddress(hmodTheme, "CloseThemeData"))(hTheme);
}
