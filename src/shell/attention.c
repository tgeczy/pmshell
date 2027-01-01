/*
 * ATTENTION.C
 *   Windows that want attention.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "attention.h"
#include "resource.h"
#include "tasks.h"
#include "util.h"

/* HSHELL_*, with the bit that says a window blinks, or fills the screen. */
#define WINDOW_DESTROYED    2
#define WINDOW_ACTIVATED    4
#define WINDOW_BLINKS       0x8006
#define WINDOW_ACTIVATEDFULL 0x8004

#define WANTING_MAX         32

static HWND s_ahwnd[WANTING_MAX];       /* the last ones; NULL is a free place */
static UINT s_iNext;

static void Forget(HWND hwnd)
{
    UINT i;

    for (i = 0; i < WANTING_MAX; i++)
    {
        if (s_ahwnd[i] == hwnd)
            s_ahwnd[i] = NULL;
    }
}

BOOL Attention_IsWantedBy(HWND hwnd)
{
    UINT i;

    for (i = 0; i < WANTING_MAX && hwnd != NULL; i++)
    {
        if (s_ahwnd[i] == hwnd)
            return TRUE;
    }

    return FALSE;
}

void Attention_GetName(HWND hwnd, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szName[256];
    UINT cchNews;

    szName[0] = L'\0';
    Tasks_GetName(hwnd, szName, ARRAYSIZE(szName));
    if (!Attention_IsWantedBy(hwnd))
    {
        Str_Copy(pszOut, cchOut, szName);
        return;
    }

    /* If there is no room for both, a long title is cut, and never the news. */
    cchNews = (UINT)wnsprintfW(pszOut, (int)cchOut, Str_Load(IDS_ATTENTION), L"");
    if (cchNews + 1 < cchOut && (UINT)lstrlenW(szName) > cchOut - 1 - cchNews)
        szName[cchOut - 1 - cchNews] = L'\0';
    wnsprintfW(pszOut, (int)cchOut, Str_Load(IDS_ATTENTION), szName);
}

void Attention_OnShellHook(WPARAM nCode, HWND hwnd)
{
    if (hwnd == NULL)
        return;

    switch (nCode)
    {
    case WINDOW_BLINKS:
        if (Attention_IsWantedBy(hwnd))
            break;
        s_ahwnd[s_iNext] = hwnd;
        s_iNext = (s_iNext + 1) % WANTING_MAX;
        break;

    case WINDOW_DESTROYED:
    case WINDOW_ACTIVATED:
    case WINDOW_ACTIVATEDFULL:
        Forget(hwnd);
        break;
    }
}
