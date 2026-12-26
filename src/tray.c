/*
 * TRAY.C
 *   The notification area when PMShell is the shell.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "tray.h"
#include "notify.h"
#include "util.h"

#include <stddef.h>
#include <tlhelp32.h>

/* What WM_COPYDATA says it carries. The other kinds are about the taskbar, which there is none of. */
#define COPYDATA_NOTIFYICON     1

/* Parts of the requests that some headers for old Windows do not have. */
#define FLAG_MESSAGE    0x01
#define FLAG_TIP        0x04
#define FLAG_STATE      0x08
#define FLAG_INFO       0x10
#define FLAG_GUID       0x20
#define STATE_HIDDEN    0x01

#define BALLOON_SHOWN   (WM_USER + 2)
#define BALLOON_TIMEOUT (WM_USER + 4)
#define BALLOON_CLICK   (WM_USER + 5)
#define ICON_SELECT     (WM_USER + 0)

#define ALLOW_MESSAGE   1       /* MSGFLT_ALLOW */

/*
 * The request as it is sent, the same from 32-bit and 64-bit programs:
 * handles are 32 bits wide. Programs built for older versions of Windows
 * send less of it, and cbSize says how much is meant.
 */
typedef struct WIREICON {
    DWORD cbSize;
    DWORD hWnd;
    DWORD uID;
    DWORD uFlags;
    DWORD uCallbackMessage;
    DWORD hIcon;
    WCHAR szTip[128];
    DWORD dwState;
    DWORD dwStateMask;
    WCHAR szInfo[256];
    DWORD uVersion;
    WCHAR szInfoTitle[64];
    DWORD dwInfoFlags;
    GUID  guidItem;
} WIREICON;

typedef struct WIREDATA {
    DWORD    dwSignature;
    DWORD    dwMessage;         /* NIM_* */
    WIREICON icon;
} WIREDATA;

/* Windows 95's request ends after 64 characters of tip. */
#define WIREICON_CB_OLDEST  (offsetof(WIREICON, szTip) + 64 * sizeof(WCHAR))

typedef BOOL (WINAPI *CHANGEFILTERPROC)(HWND hwnd, UINT uMsg, DWORD dwAction, void *pv);

static const WCHAR c_szTrayClass[] = L"Shell_TrayWnd";

static HWND      s_hwndTray;
static TRAYICON *s_pIcons;
static UINT      s_cIcons;
static UINT      s_cRoom;
static DWORD     s_idLast;

/* ---- The list ---- */

static void Remove(UINT iIcon)
{
    s_cIcons--;
    MoveMemory(&s_pIcons[iIcon], &s_pIcons[iIcon + 1], (s_cIcons - iIcon) * sizeof(*s_pIcons));
}

/* A program that was ended by force has not taken its icons back. */
static void RemoveOrphans(void)
{
    UINT i = s_cIcons;

    while (i-- > 0)
    {
        if (!IsWindow(s_pIcons[i].hwnd))
            Remove(i);
    }
}

static HWND WindowOf(const WIREICON *pwi)
{
    return (HWND)(LONG_PTR)(LONG)pwi->hWnd;
}

static TRAYICON *Find(const WIREICON *pwi)
{
    UINT i;

    for (i = 0; i < s_cIcons; i++)
    {
        TRAYICON *pti = &s_pIcons[i];

        if (pwi->uFlags & FLAG_GUID ? pti->fGuid && IsEqualGUID(&pti->guid, &pwi->guidItem) :
            pti->hwnd == WindowOf(pwi) && pti->uID == pwi->uID)
            return pti;
    }

    return NULL;
}

static TRAYICON *Add(const WIREICON *pwi)
{
    TRAYICON *pti;

    if (s_cIcons == s_cRoom)
    {
        UINT cRoom = s_cRoom + 16;
        TRAYICON *pNew = s_pIcons ? Mem_Realloc(s_pIcons, cRoom * sizeof(*pNew)) : Mem_Alloc(cRoom * sizeof(*pNew));

        if (pNew == NULL)
            return NULL;
        s_pIcons = pNew;
        s_cRoom = cRoom;
    }

    pti = &s_pIcons[s_cIcons++];
    ZeroMemory(pti, sizeof(*pti));
    pti->idIcon = ++s_idLast;
    pti->hwnd = WindowOf(pwi);
    pti->uID = pwi->uID;
    pti->fGuid = (pwi->uFlags & FLAG_GUID) != 0;
    pti->guid = pwi->guidItem;
    return pti;
}

/* ---- What programs ask for ---- */

static void Update(TRAYICON *pti, const WIREICON *pwi)
{
    if (pwi->uFlags & FLAG_MESSAGE)
        pti->uCallback = pwi->uCallbackMessage;
    if (pwi->uFlags & FLAG_TIP)
        Str_Copy(pti->szTip, ARRAYSIZE(pti->szTip), pwi->szTip);
    if ((pwi->uFlags & FLAG_STATE) && (pwi->dwStateMask & STATE_HIDDEN))
        pti->fHidden = (pwi->dwState & STATE_HIDDEN) != 0;

    if (pwi->uFlags & FLAG_INFO)
        Notify_Show(pti->idIcon, pwi->szInfoTitle, pwi->szInfo, pwi->dwInfoFlags);
}

static BOOL OnRequest(DWORD dwMessage, const WIREICON *pwi)
{
    TRAYICON *pti;

    RemoveOrphans();
    pti = Find(pwi);

    switch (dwMessage)
    {
    case NIM_ADD:
        if (pti != NULL || !IsWindow(WindowOf(pwi)))
            return FALSE;
        pti = Add(pwi);
        /* fall through */

    case NIM_MODIFY:
        if (pti == NULL)
            return FALSE;
        Update(pti, pwi);
        return TRUE;

    case NIM_DELETE:
        if (pti == NULL)
            return FALSE;
        Remove((UINT)(pti - s_pIcons));
        return TRUE;

    case NIM_SETVERSION:
        if (pti == NULL)
            return FALSE;
        pti->uVersion = pwi->uVersion;
        return TRUE;

    case NIM_SETFOCUS:
        return pti != NULL;
    }

    return FALSE;
}

/* The data is from another program, whichever it may be: nothing in it is taken on trust. */
static BOOL OnCopyData(const COPYDATASTRUCT *pcds)
{
    static WIREDATA s_wd;

    if (pcds == NULL || pcds->dwData != COPYDATA_NOTIFYICON || pcds->lpData == NULL ||
        pcds->cbData < offsetof(WIREDATA, icon) + offsetof(WIREICON, szTip))
        return FALSE;

    ZeroMemory(&s_wd, sizeof(s_wd));
    CopyMemory(&s_wd, pcds->lpData, min(pcds->cbData, sizeof(s_wd)));

    if (s_wd.icon.cbSize <= WIREICON_CB_OLDEST)
    {
        ZeroMemory((BYTE *)&s_wd.icon + WIREICON_CB_OLDEST, sizeof(s_wd.icon) - WIREICON_CB_OLDEST);
        s_wd.icon.uFlags &= ~(DWORD)(FLAG_STATE | FLAG_INFO | FLAG_GUID);
    }

    s_wd.icon.szTip[ARRAYSIZE(s_wd.icon.szTip) - 1] = L'\0';
    s_wd.icon.szInfo[ARRAYSIZE(s_wd.icon.szInfo) - 1] = L'\0';
    s_wd.icon.szInfoTitle[ARRAYSIZE(s_wd.icon.szInfoTitle) - 1] = L'\0';
    return OnRequest(s_wd.dwMessage, &s_wd.icon);
}

static LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_COPYDATA)
        return OnCopyData((const COPYDATASTRUCT *)lParam);

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

/* ---- For the rest of the program ---- */

/* Programs with fewer rights than ours may send their icons as well. */
static void LetEveryoneIn(HWND hwnd)
{
    CHANGEFILTERPROC pfnChangeFilter = (CHANGEFILTERPROC)(void *)GetProcAddress(
        GetModuleHandleW(L"user32.dll"), "ChangeWindowMessageFilterEx");

    if (pfnChangeFilter != NULL)
        pfnChangeFilter(hwnd, WM_COPYDATA, ALLOW_MESSAGE, NULL);
}

BOOL Tray_Start(void)
{
    static BOOL s_fRegistered;
    WNDCLASSW wc;

    if (s_hwndTray != NULL)
        return TRUE;

    if (!s_fRegistered)
    {
        ZeroMemory(&wc, sizeof(wc));
        wc.lpfnWndProc = TrayWndProc;
        wc.hInstance = g_hInst;
        wc.lpszClassName = c_szTrayClass;
        s_fRegistered = RegisterClassW(&wc) != 0;
    }

    /* Never shown: it is there to be found and written to. */
    s_hwndTray = CreateWindowExW(WS_EX_TOOLWINDOW, c_szTrayClass, NULL, WS_POPUP,
        0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
    if (s_hwndTray == NULL)
        return FALSE;

    LetEveryoneIn(s_hwndTray);
    SendNotifyMessageW(HWND_BROADCAST, RegisterWindowMessageW(L"TaskbarCreated"), 0, 0);
    return TRUE;
}

void Tray_Stop(void)
{
    Notify_Stop();

    if (s_hwndTray != NULL)
        DestroyWindow(s_hwndTray);

    s_hwndTray = NULL;
    Mem_Free(s_pIcons);
    s_pIcons = NULL;
    s_cIcons = 0;
    s_cRoom = 0;
}

const TRAYICON *Tray_Get(UINT iIcon)
{
    UINT i;

    if (iIcon == 0)
        RemoveOrphans();

    for (i = 0; i < s_cIcons; i++)
    {
        if (!s_pIcons[i].fHidden && iIcon-- == 0)
            return &s_pIcons[i];
    }

    return NULL;
}

static void GetProgramName(HWND hwnd, WCHAR *pszOut, UINT cchOut)
{
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    DWORD idProcess = 0;
    PROCESSENTRY32W pe;
    BOOL fMore;

    pszOut[0] = L'\0';
    if (hSnapshot == INVALID_HANDLE_VALUE)
        return;

    GetWindowThreadProcessId(hwnd, &idProcess);
    pe.dwSize = sizeof(pe);

    for (fMore = Process32FirstW(hSnapshot, &pe); fMore; fMore = Process32NextW(hSnapshot, &pe))
    {
        if (pe.th32ProcessID == idProcess)
        {
            Str_Copy(pszOut, cchOut, pe.szExeFile);
            PathRemoveExtensionW(pszOut);
            break;
        }
    }

    CloseHandle(hSnapshot);
}

void Tray_GetName(const TRAYICON *pti, WCHAR *pszOut, UINT cchOut)
{
    WCHAR *psz;

    Str_Copy(pszOut, cchOut, pti->szTip);
    if (pszOut[0] == L'\0')
        GetProgramName(pti->hwnd, pszOut, cchOut);

    /* A tip may have several lines; a list entry has one. */
    for (psz = pszOut; *psz != L'\0'; psz++)
    {
        if (*psz < L' ')
            *psz = L' ';
    }
}

/* From version 4 on the message has the event and the number in one, and the place in the other. */
static void Post(const TRAYICON *pti, UINT uEvent)
{
    POINT pt;

    if (pti->uCallback == 0)
        return;

    if (pti->uVersion >= 4)
    {
        GetCursorPos(&pt);
        PostMessageW(pti->hwnd, pti->uCallback, MAKEWPARAM(pt.x, pt.y), MAKELPARAM(uEvent, pti->uID));
    }
    else
    {
        PostMessageW(pti->hwnd, pti->uCallback, pti->uID, uEvent);
    }
}

BOOL Tray_Tell(DWORD idIcon, int nAction)
{
    const TRAYICON *pti = NULL;
    DWORD idProcess = 0;
    UINT i;

    for (i = 0; i < s_cIcons; i++)
    {
        if (s_pIcons[i].idIcon == idIcon)
            pti = &s_pIcons[i];
    }

    if (pti == NULL || !IsWindow(pti->hwnd))
        return FALSE;

    /* Whatever it opens has to be able to come to the front. */
    if (nAction != TRAY_BALLOONSHOWN && nAction != TRAY_BALLOONGONE)
    {
        GetWindowThreadProcessId(pti->hwnd, &idProcess);
        AllowSetForegroundWindow(idProcess);
    }

    switch (nAction)
    {
    case TRAY_CLICK:
    case TRAY_DOUBLECLICK:
        Post(pti, WM_LBUTTONDOWN);
        Post(pti, WM_LBUTTONUP);
        if (pti->uVersion >= 3)
            Post(pti, ICON_SELECT);
        if (nAction == TRAY_DOUBLECLICK)
        {
            Post(pti, WM_LBUTTONDBLCLK);
            Post(pti, WM_LBUTTONUP);
        }
        break;

    case TRAY_MENU:
        Post(pti, WM_RBUTTONDOWN);
        Post(pti, WM_RBUTTONUP);
        if (pti->uVersion >= 3)
            Post(pti, WM_CONTEXTMENU);
        break;

    case TRAY_BALLOONSHOWN: Post(pti, BALLOON_SHOWN);   break;
    case TRAY_BALLOONGONE:  Post(pti, BALLOON_TIMEOUT); break;
    case TRAY_BALLOONCLICK: Post(pti, BALLOON_CLICK);   break;
    }

    return TRUE;
}
