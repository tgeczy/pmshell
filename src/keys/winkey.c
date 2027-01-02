/*
 * WINKEY.C
 *   The Windows key by itself.
 *
 *   A hot key would not do: Windows reports it when the key goes down,
 *   also on the way to Windows+R. So the keyboard is watched, only while
 *   the setting is on. Every key is passed on untouched.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "dialogs.h"
#include "winkey.h"
#include "frame.h"
#include "hotkeys.h"
#include "search.h"
#include "settings.h"
#include "sysint.h"
#include "util.h"
#include "wayback.h"
#include "workspace.h"

#include <tlhelp32.h>

/* Sent by the watching thread to itself. */
#define TM_TAPPED       (WM_APP + 1)

/* A key that no keyboard has and no program knows. */
#define VK_NOBODYS      0xE8

/* Programs that are known to want the key, and what the user calls them. */
static const struct {
    const WCHAR *pszFile;
    const WCHAR *pszName;
} c_aHolders[] = {
    { L"StartMenu.exe",        L"Open-Shell" },
    { L"ClassicStartMenu.exe", L"Classic Shell" },
};

static HANDLE s_hThread;
static DWORD  s_idThread;

/* ---- Which key was it ---- */

BOOL WinKey_IsTap(UINT vkKey, BOOL fDown, BOOL fHeld, BOOL fModifiers)
{
    static UINT s_vkAlone;      /* the Windows key that is down, with nothing after it */
    BOOL fTap = FALSE;

    if (vkKey == VK_LWIN || vkKey == VK_RWIN)
    {
        if (!fDown)
        {
            /*
             * We may be told before a program that keeps the key for itself,
             * as NVDA does to send it to another computer. Then Windows never
             * got it, and it is not ours either.
             */
            fTap = (fHeld && s_vkAlone == vkKey);
            s_vkAlone = 0;
        }
        else if (!fHeld)
            s_vkAlone = fModifiers ? 0 : vkKey;
    }
    else if (fDown)
        s_vkAlone = 0;

    return fTap;
}

/* ---- Watching ---- */

static BOOL IsDown(int vkKey)
{
    return GetAsyncKeyState(vkKey) < 0;
}

/*
 * Windows lets a program come to the front only if the last key was
 * meant for it. The key nobody has is pressed to be that key. Pressed
 * before the Windows key goes up, it also keeps Microsoft's Start shut:
 * the Windows key was then not pressed by itself.
 */
static void PressNobodysKey(void)
{
    INPUT aInput[2];

    ZeroMemory(aInput, sizeof(aInput));
    aInput[0].type = aInput[1].type = INPUT_KEYBOARD;
    aInput[0].ki.wVk = aInput[1].ki.wVk = VK_NOBODYS;
    aInput[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(ARRAYSIZE(aInput), aInput, sizeof(aInput[0]));
}

/* Windows waits for this before the key goes on, so it does next to nothing. */
static LRESULT CALLBACK OnKeyboard(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION)
    {
        const KBDLLHOOKSTRUCT *pkey = (const KBDLLHOOKSTRUCT *)lParam;
        BOOL fDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);

        /* The state of the keys is still the one before this key. */
        if (WinKey_IsTap(pkey->vkCode, fDown, IsDown((int)pkey->vkCode),
            IsDown(pkey->vkCode == VK_LWIN ? VK_RWIN : VK_LWIN) || IsDown(VK_CONTROL) || IsDown(VK_MENU) || IsDown(VK_SHIFT)))
        {
            PressNobodysKey();
            PostThreadMessageW(GetCurrentThreadId(), TM_TAPPED, 0, 0);
        }
    }

    return CallNextHookEx(NULL, nCode, wParam, lParam);
}

/* A thread of its own: no window that is busy may hold up the keyboard. */
static DWORD WINAPI WatchThread(void *pv)
{
    HHOOK hHook = SetWindowsHookExW(WH_KEYBOARD_LL, OnKeyboard, g_hInst, 0);
    MSG msg;

    (void)pv;

    if (hHook == NULL)
        return 0;

    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        if (msg.hwnd == NULL && msg.message == TM_TAPPED)
        {
            PressNobodysKey();
            PostMessageW(g_hwndFrame, WM_WINKEY, 0, 0);
        }
    }

    UnhookWindowsHookEx(hHook);
    return 0;
}

BOOL WinKey_Watch(BOOL fWatch)
{
    /* It ended by itself: Windows would not let it. Now it is tried again. */
    if (s_hThread != NULL && WaitForSingleObject(s_hThread, 0) == WAIT_OBJECT_0)
    {
        CloseHandle(s_hThread);
        s_hThread = NULL;
    }

    if (fWatch == (s_hThread != NULL))
        return TRUE;

    if (fWatch)
    {
        s_hThread = CreateThread(NULL, 0, WatchThread, NULL, 0, &s_idThread);
        if (s_hThread != NULL)
            SetThreadPriority(s_hThread, THREAD_PRIORITY_HIGHEST);
        return s_hThread != NULL;
    }

    /* It has no queue to take the message until it has started. */
    while (!PostThreadMessageW(s_idThread, WM_QUIT, 0, 0) &&
        WaitForSingleObject(s_hThread, 10) == WAIT_TIMEOUT)
        ;

    CloseHandle(s_hThread);
    s_hThread = NULL;
    return TRUE;
}

/* ---- Who else has it ---- */

static const WCHAR *FindKnownHolder(void)
{
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    const WCHAR *pszName = NULL;
    PROCESSENTRY32W pe;
    BOOL fMore;
    UINT i;

    if (hSnapshot == INVALID_HANDLE_VALUE)
        return NULL;

    pe.dwSize = sizeof(pe);
    for (fMore = Process32FirstW(hSnapshot, &pe); fMore && pszName == NULL; fMore = Process32NextW(hSnapshot, &pe))
    {
        for (i = 0; i < ARRAYSIZE(c_aHolders); i++)
        {
            if (lstrcmpiW(pe.szExeFile, c_aHolders[i].pszFile) == 0)
                pszName = c_aHolders[i].pszName;
        }
    }

    CloseHandle(hSnapshot);
    return pszName;
}

/* Windows gives a hot key to one program only. */
static BOOL IsHotKeyFree(UINT vkKey)
{
    if (!RegisterHotKey(NULL, 1, MOD_WIN, vkKey))
        return FALSE;

    UnregisterHotKey(NULL, 1);
    return TRUE;
}

BOOL WinKey_GetHolder(WCHAR *pszOut, UINT cchOut)
{
    const WCHAR *pszName = FindKnownHolder();

    if (pszName == NULL)
    {
        /* Beside Explorer it is Explorer that has the key, as it should. */
        if (!g_sysint.IsShell() || (IsHotKeyFree(VK_LWIN) && IsHotKeyFree(VK_RWIN)))
            return FALSE;

        pszName = Str_Load(IDS_WINKEYOTHER);
    }

    Str_Copy(pszOut, cchOut, pszName);
    return TRUE;
}

/* ---- What it does ---- */

static BOOL IsHere(void)
{
    return GetActiveWindow() == g_hwndFrame && g_sysint.IsInFront();
}

void WinKey_On(void)
{
    if (!IsHere())
    {
        /* From another program one comes back to the list; from the list, to the groups behind it. */
        if (!IsWindowEnabled(g_hwndFrame) && g_sysint.IsInFront() && Dlg_LeaveGroups())
            PostMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_PMSHELL, 0);
        else
            g_sysint.SwitchTo(g_hwndFrame);
        return;
    }

    /* There already. An open menu closes, and the keyboard goes to the group. */
    EndMenu();
    Workspace_FocusActive();
}

/* The programs of the group that was open last, also if the Desktop is open now. */
static void GoToPrograms(void)
{
    PMGROUP *pg = Workspace_GetPrograms();
    BOOL fHere = IsHere();

    /* Behind a dialog of ours nothing can be opened. */
    if (pg == NULL || !IsWindowEnabled(g_hwndFrame))
    {
        if (pg != NULL && Dlg_LeaveGroups())
            PostMessageW(g_hwndFrame, WM_WINKEY, 0, 0);
        else
            g_sysint.SwitchTo(g_hwndFrame);
        return;
    }

    if (fHere && pg == Workspace_GetActive() && WayBack_Go())
        return;
    WayBack_Note();

    if (fHere)
        EndMenu();

    /* Opened before PMShell comes forward, or a screen reader would hear of the last window on the way. */
    Workspace_OpenGroup(pg, -1);
    if (!fHere)
    {
        Frame_ForgetFocus();
        g_sysint.SwitchTo(g_hwndFrame);
    }
}

void WinKey_OnTap(void)
{
    switch (g_settings.nWinKey)
    {
    case WINKEY_PROGRAMS:
        GoToPrograms();
        break;

    case WINKEY_FIND:
        /* In the box already: back to where the key was pressed, or else to the programs, so that it always does something. */
        if (IsHere() && Search_HasFocus())
        {
            if (!WayBack_Go())
                GoToPrograms();
        }
        else
        {
            WayBack_Note();
            EndMenu();
            Search_Show();
        }
        break;
    }
}
