/*
 * SHORTCUTKEYS.C
 *   The keys that shortcuts have of their own.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "shortcutkeys.h"
#include "hotkeys.h"
#include "itemops.h"
#include "model.h"
#include "shortcut.h"
#include "sysint.h"
#include "util.h"
#include "parcel.h"

typedef struct KEYITEM {
    UINT  fModifiers;
    UINT  vkKey;
    WCHAR szPath[MAX_PATH];
} KEYITEM;

typedef struct KEYLIST {
    DWORD   dwTurn;             /* which reading this is; only the last one counts */
    HDESK   hDesk;
    UINT    cItems;
    KEYITEM aItems[1];
} KEYLIST;

static BOOL     s_fTaken;
static DWORD    s_dwTurn;
static KEYLIST *s_pList;        /* those whose keys we have asked for */

/* ---- Reading, on a thread ---- */

/* Leaves only the shortcuts that have a key. */
static void ReadKeys(KEYLIST *pkl)
{
    UINT cWithKey = 0;
    UINT i;

    for (i = 0; i < pkl->cItems && cWithKey < SHORTCUTKEYS_MAX; i++)
    {
        KEYITEM *pki = &pkl->aItems[i];

        if (!Shortcut_GetKey(pki->szPath, &pki->fModifiers, &pki->vkKey))
            continue;
        if (i != cWithKey)
            pkl->aItems[cWithKey] = *pki;
        cWithKey++;
    }

    pkl->cItems = cWithKey;
}

static DWORD WINAPI ReadThread(void *pv)
{
    KEYLIST *pkl = (KEYLIST *)pv;

    ReadKeys(pkl);

    /* Only a thread of the same desktop may write to a window. */
    SetThreadDesktop(pkl->hDesk);
    if (!Parcel_Post(g_hwndFrame, WM_SHORTCUTKEYS, 0, pkl))
        Mem_Free(pkl);
    return 0;
}

static UINT CountFiles(void)
{
    UINT cFiles = 0;
    UINT i;

    for (i = 0; i < Model_CountAll(); i++)
        cFiles += Model_GetAny(i)->cItems;
    return cFiles;
}

static KEYLIST *MakeList(void)
{
    KEYLIST *pkl = (KEYLIST *)Mem_Alloc(sizeof(*pkl) + CountFiles() * sizeof(KEYITEM));
    UINT i, j;

    if (pkl == NULL)
        return NULL;

    pkl->dwTurn = ++s_dwTurn;
    pkl->hDesk = GetThreadDesktop(GetCurrentThreadId());

    for (i = 0; i < Model_CountAll(); i++)
    {
        const PMGROUP *pg = Model_GetAny(i);

        for (j = 0; !pg->fApps && j < pg->cItems; j++)
        {
            if (!pg->pItems[j].fPlace)
                Str_Copy(pkl->aItems[pkl->cItems++].szPath, MAX_PATH, pg->pItems[j].pszPath);
        }
    }

    return pkl;
}

/* ---- Taking ---- */

static void Ask(BOOL fTake)
{
    UINT i;

    /* Two may have the same key, or another program has it: the first one has it then, as with Explorer. */
    for (i = 0; s_pList != NULL && i < s_pList->cItems; i++)
        g_sysint.TakeHotKey(HOTKEY_SHORTCUTS + (int)i, s_pList->aItems[i].fModifiers | MOD_NOREPEAT,
            s_pList->aItems[i].vkKey, fTake);
}

static void Forget(void)
{
    Ask(FALSE);
    Mem_Free(s_pList);
    s_pList = NULL;
}

void ShortcutKeys_Update(void)
{
    KEYLIST *pkl;
    HANDLE hThread;

    if (!s_fTaken || (pkl = MakeList()) == NULL)
        return;

    hThread = CreateThread(NULL, 0, ReadThread, pkl, 0, NULL);
    if (hThread == NULL)
        Mem_Free(pkl);
    else
        CloseHandle(hThread);
}

void ShortcutKeys_OnRead(void *pvList)
{
    KEYLIST *pkl = (KEYLIST *)pvList;

    if (pkl == NULL)
        return;

    if (!s_fTaken || pkl->dwTurn != s_dwTurn)
    {
        Mem_Free(pkl);
        return;
    }

    Forget();
    s_pList = pkl;
    Ask(TRUE);
}

void ShortcutKeys_Take(BOOL fTake)
{
    s_fTaken = fTake;
    if (fTake)
        ShortcutKeys_Update();
    else
        Forget();
}

void ShortcutKeys_On(int idHotKey)
{
    UINT i = (UINT)(idHotKey - HOTKEY_SHORTCUTS);
    WCHAR szPath[MAX_PATH];

    if (s_pList == NULL || idHotKey < HOTKEY_SHORTCUTS || i >= s_pList->cItems)
        return;

    /* Held down, it would start the program again and again. */
    if (HotKeys_IsRepeat(s_pList->aItems[i].vkKey))
        return;

    /* What starts may change the groups, and this list with them. */
    Str_Copy(szPath, ARRAYSIZE(szPath), s_pList->aItems[i].szPath);
    Items_Start(NULL, szPath, FALSE);
}
