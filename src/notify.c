/*
 * NOTIFY.C
 *   Balloons, and the last ones there were.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "notify.h"
#include "tray.h"
#include "util.h"

#define NOTES_MAX           20
#define TIP_CX              300
#define SECONDS_DEFAULT     7

/* "Show notifications for" in the Ease of Access settings; Windows Vista and later. */
#define GET_MESSAGEDURATION 0x2016

static NOTE     s_aNotes[NOTES_MAX];    /* a ring */
static UINT     s_cNotes;
static UINT     s_iNewest;
static HWND     s_hwndTip;
static DWORD    s_idShown;              /* the icon whose balloon is up, or 0 */
static UINT_PTR s_idTimer;
static WNDPROC  s_pfnTip;

/* ---- The balloon ---- */

static void Hide(int nWhy)
{
    DWORD idIcon = s_idShown;

    if (idIcon == 0)
        return;

    s_idShown = 0;
    KillTimer(NULL, s_idTimer);

    /* A new one is made each time, or the text of the last would be read again. */
    DestroyWindow(s_hwndTip);
    s_hwndTip = NULL;
    Tray_Tell(idIcon, nWhy);
}

static LRESULT CALLBACK TipProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    WNDPROC pfnTip = s_pfnTip;

    if (uMsg == WM_LBUTTONUP)
    {
        Hide(TRAY_BALLOONCLICK);
        return 0;
    }

    return CallWindowProcW(pfnTip, hwnd, uMsg, wParam, lParam);
}

static UINT GetDuration(void)
{
    ULONG cSeconds = 0;

    if (!SystemParametersInfoW(GET_MESSAGEDURATION, 0, &cSeconds, 0) || cSeconds == 0)
        cSeconds = SECONDS_DEFAULT;

    return (UINT)cSeconds * 1000;
}

/* Also shows the balloon: asked for from another program's call, it is put off until that is answered. */
static VOID CALLBACK TipTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idTimer, DWORD dwTime);

static BOOL MakeTip(const NOTE *pn)
{
    TOOLINFOW ti;
    RECT rcWork;

    s_hwndTip = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASSW, NULL,
        WS_POPUP | TTS_BALLOON | TTS_NOPREFIX | TTS_ALWAYSTIP,
        0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
    if (s_hwndTip == NULL)
        return FALSE;

    s_pfnTip = (WNDPROC)SetWindowLongPtrW(s_hwndTip, GWLP_WNDPROC, (LONG_PTR)TipProc);

    ZeroMemory(&ti, sizeof(ti));
    ti.cbSize = TTTOOLINFOW_V1_SIZE;
    ti.uFlags = TTF_TRACK | TTF_ABSOLUTE;
    ti.hwnd = g_hwndFrame;
    ti.lpszText = (WCHAR *)pn->szText;

    SendMessageW(s_hwndTip, TTM_SETMAXTIPWIDTH, 0, TIP_CX);
    SendMessageW(s_hwndTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    if (pn->szTitle[0] != L'\0')
        SendMessageW(s_hwndTip, TTM_SETTITLEW, min(pn->dwFlags & 0x0F, 3), (LPARAM)pn->szTitle);

    /* Where the notification area would be. */
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0);
    SendMessageW(s_hwndTip, TTM_TRACKPOSITION, 0, MAKELPARAM(rcWork.right - 24, rcWork.bottom - 8));
    SendMessageW(s_hwndTip, TTM_TRACKACTIVATE, TRUE, (LPARAM)&ti);
    return TRUE;
}

static VOID CALLBACK TipTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idTimer, DWORD dwTime)
{
    (void)hwnd;
    (void)uMsg;
    (void)dwTime;

    if (s_hwndTip != NULL)
    {
        Hide(TRAY_BALLOONGONE);
        return;
    }

    KillTimer(NULL, idTimer);
    if (MakeTip(&s_aNotes[s_iNewest]))
    {
        s_idTimer = SetTimer(NULL, 0, GetDuration(), TipTimerProc);
        Tray_Tell(s_idShown, TRAY_BALLOONSHOWN);
    }
    else
    {
        s_idShown = 0;
    }
}

/* ---- For the rest of the program ---- */

void Notify_Show(DWORD idIcon, const WCHAR *pszTitle, const WCHAR *pszText, DWORD dwFlags)
{
    NOTE *pn;

    if (pszText[0] == L'\0')
    {
        if (idIcon == s_idShown)
            Hide(TRAY_BALLOONGONE);
        return;
    }

    Hide(TRAY_BALLOONGONE);

    s_iNewest = (s_iNewest + 1) % NOTES_MAX;
    s_cNotes = min(s_cNotes + 1, NOTES_MAX);

    pn = &s_aNotes[s_iNewest];
    pn->idIcon = idIcon;
    pn->dwFlags = dwFlags;
    Str_Copy(pn->szTitle, ARRAYSIZE(pn->szTitle), pszTitle);
    Str_Copy(pn->szText, ARRAYSIZE(pn->szText), pszText);

    s_idShown = idIcon;
    s_idTimer = SetTimer(NULL, 0, USER_TIMER_MINIMUM, TipTimerProc);
}

void Notify_Stop(void)
{
    Hide(TRAY_BALLOONGONE);
}

const NOTE *Notify_Get(UINT iNote)
{
    return iNote < s_cNotes ? &s_aNotes[(s_iNewest + NOTES_MAX - iNote) % NOTES_MAX] : NULL;
}
