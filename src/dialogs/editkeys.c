/*
 * editkeys.c
 *
 * Ctrl+A in every edit field: see editkeys.h.
 *
 * Copyright (c) 2026 Tamas Geczy
 * Licensed under the MIT License.
 */

#include "editkeys.h"

static BOOL IsEdit(HWND hwnd)
{
    WCHAR szClass[8];

    return GetClassNameW(hwnd, szClass, ARRAYSIZE(szClass)) != 0 && lstrcmpiW(szClass, L"Edit") == 0;
}

static LRESULT CALLBACK OnMessage(int nCode, WPARAM wParam, LPARAM lParam)
{
    MSG *pmsg = (MSG *)lParam;

    if (nCode == HC_ACTION && wParam == PM_REMOVE && pmsg->message == WM_KEYDOWN && pmsg->wParam == 'A' &&
        GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0 && IsEdit(pmsg->hwnd))
    {
        SendMessageW(pmsg->hwnd, EM_SETSEL, 0, -1);
        pmsg->message = WM_NULL;    /* or some fields beep at the letter */
    }
    return CallNextHookEx(NULL, nCode, wParam, lParam);
}

void EditKeys_Start(void)
{
    SetWindowsHookExW(WH_GETMESSAGE, OnMessage, NULL, GetCurrentThreadId());
}
