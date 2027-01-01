/*
 * NUMBERKEYS.C
 *   Windows+1 to Windows+9 and Windows+0.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "numberkeys.h"
#include "apps.h"
#include "appwindows.h"
#include "desks.h"
#include "hotkeys.h"
#include "itemops.h"
#include "model.h"
#include "settings.h"
#include "sysint.h"
#include "util.h"
#include "volumebox.h"

#define WINDOWS_MAX     64

static BOOL s_fTaken;
static BOOL s_afHave[2 * NUMBERKEYS];

/* ---- Taking ---- */

/* One is the key by itself, the other one with Shift. FALSE if another program has it. */
static BOOL Ask(UINT i, BOOL fTake)
{
    UINT nKey = i % NUMBERKEYS + 1;

    if (s_afHave[i] == fTake)
        return TRUE;

    s_afHave[i] = g_sysint.TakeHotKey(HOTKEY_NUMBERS + (int)i,
        MOD_WIN | MOD_NOREPEAT | (i >= NUMBERKEYS ? MOD_SHIFT : 0u), L'0' + nKey % NUMBERKEYS, fTake) && fTake;
    return s_afHave[i] == fTake;
}

void NumberKeys_GetKeyName(UINT nKey, WCHAR *pszOut, UINT cchOut)
{
    wnsprintfW(pszOut, (int)cchOut, Str_Load(IDS_NUMBERKEY), nKey % NUMBERKEYS);
}

void NumberKeys_Take(BOOL fTake)
{
    WCHAR szPath[MAX_PATH];
    WCHAR szKey[32];
    WCHAR szHeld[256] = L"";
    UINT i;

    s_fTaken = fTake;
    for (i = 0; i < 2 * NUMBERKEYS; i++)
    {
        /* Only one that has a program is missed. */
        if (Ask(i, fTake) || i >= NUMBERKEYS || g_sysint.HasAppHost() ||
            !NumberKeys_Get(i + 1, szPath, ARRAYSIZE(szPath)))
            continue;

        NumberKeys_GetKeyName(i + 1, szKey, ARRAYSIZE(szKey));
        if (szHeld[0] != L'\0')
            Str_Cat(szHeld, ARRAYSIZE(szHeld), L", ");
        Str_Cat(szHeld, ARRAYSIZE(szHeld), szKey);
    }

    if (szHeld[0] != L'\0')
        HotKeys_TellHeld(szHeld);
}

void NumberKeys_Retry(void)
{
    UINT i;

    for (i = 0; s_fTaken && i < 2 * NUMBERKEYS; i++)
        Ask(i, TRUE);
}

/* ---- Which program ---- */

/* An app is no file; if the group of apps is not there, nobody can say. Nor is a place such as the Recycle Bin, "::...". */
static BOOL IsThere(const WCHAR *pszPath)
{
    const PMGROUP *pgApps = Model_FindAny(APPS_REL);

    if (Apps_IsApp(pszPath))
        return pgApps == NULL || Model_FindItemByPath(pgApps, pszPath) >= 0;

    return pszPath[0] == L':' || PathFileExistsW(pszPath);
}

/*
 * The same file in another group: it may have been moved there without us,
 * or its group has another name now. Only if there is no other by that name:
 * the key would start a program that nobody gave it to.
 */
static const WCHAR *FindElsewhere(const WCHAR *pszPath)
{
    const WCHAR *pszFile = PathFindFileNameW(pszPath);
    const WCHAR *pszFound = NULL;
    UINT i, j;

    for (i = 0; i < Model_CountAll(); i++)
    {
        const PMGROUP *pg = Model_GetAny(i);

        for (j = 0; !pg->fApps && j < pg->cItems; j++)
        {
            if (pg->pItems[j].fPlace || lstrcmpiW(PathFindFileNameW(pg->pItems[j].pszPath), pszFile) != 0 ||
                !PathFileExistsW(pg->pItems[j].pszPath))
                continue;
            if (pszFound != NULL)
                return NULL;
            pszFound = pg->pItems[j].pszPath;
        }
    }

    return pszFound;
}

BOOL NumberKeys_Get(UINT nKey, WCHAR *pszPath, UINT cchPath)
{
    const WCHAR *pszNew;

    Settings_GetNumberKey(nKey, pszPath, cchPath);
    if (pszPath[0] == L'\0')
        return FALSE;
    if (IsThere(pszPath))
        return TRUE;

    /* If it is nowhere, that is not written down: it may be on a drive that comes back. */
    pszNew = Apps_IsApp(pszPath) ? NULL : FindElsewhere(pszPath);
    if (pszNew != NULL)
        Settings_SetNumberKey(nKey, pszNew);
    Str_Copy(pszPath, cchPath, pszNew != NULL ? pszNew : L"");
    return pszNew != NULL;
}

UINT NumberKeys_Find(const WCHAR *pszPath)
{
    WCHAR szPath[MAX_PATH];
    UINT n;

    for (n = 1; n <= NUMBERKEYS; n++)
    {
        if (NumberKeys_Get(n, szPath, ARRAYSIZE(szPath)) && lstrcmpiW(szPath, pszPath) == 0)
            return n;
    }

    return 0;
}

void NumberKeys_Set(UINT nKey, const WCHAR *pszPath)
{
    UINT nBefore = pszPath != NULL ? NumberKeys_Find(pszPath) : 0;

    if (nBefore != 0 && nBefore != nKey)
        Settings_SetNumberKey(nBefore, NULL);
    Settings_SetNumberKey(nKey, pszPath);
}

void NumberKeys_OnMoved(const WCHAR *pszPath, const WCHAR *pszNewPath)
{
    WCHAR szPath[MAX_PATH];
    UINT n;

    /* It may have been copied, or not moved at all. */
    if (PathFileExistsW(pszPath) || !PathFileExistsW(pszNewPath))
        return;

    for (n = 1; n <= NUMBERKEYS; n++)
    {
        Settings_GetNumberKey(n, szPath, ARRAYSIZE(szPath));
        if (lstrcmpiW(szPath, pszPath) == 0)
            Settings_SetNumberKey(n, pszNewPath);
    }
}

void NumberKeys_GetProgramName(const WCHAR *pszPath, WCHAR *pszOut, UINT cchOut)
{
    UINT i;
    int iItem;

    for (i = 0; i < Model_CountAll(); i++)
    {
        iItem = Model_FindItemByPath(Model_GetAny(i), pszPath);
        if (iItem >= 0)
        {
            Str_Copy(pszOut, cchOut, Model_GetAny(i)->pItems[iItem].pszName);
            return;
        }
    }

    Str_Copy(pszOut, cchOut, PathFindFileNameW(pszPath));
    PathRemoveExtensionW(pszOut);
}

/* ---- Pressed ---- */

static BOOL IsInFront(HWND hwnd)
{
    HWND hwndFront = g_sysint.GetFront();

    return hwndFront != NULL && (hwnd == hwndFront || hwnd == GetAncestor(hwndFront, GA_ROOTOWNER));
}

/* FALSE if it has no window. */
static BOOL GoToWindow(const WCHAR *pszPath)
{
    HWND ahwnd[WINDOWS_MAX];
    UINT c = AppWindows_List(pszPath, ahwnd, ARRAYSIZE(ahwnd));

    if (c == 0)
        return FALSE;

    /* Always the one that was not used for the longest time, so that all of them have their turn. */
    if (!IsInFront(ahwnd[0]))
        Desks_SwitchTo(ahwnd[0]);
    else if (c > 1)
        Desks_SwitchTo(ahwnd[c - 1]);
    else
        g_sysint.Minimize(ahwnd[0]);
    return TRUE;
}

BOOL NumberKeys_On(int idHotKey)
{
    UINT i = (UINT)(idHotKey - HOTKEY_NUMBERS);
    WCHAR szPath[MAX_PATH];
    WCHAR szKey[32];

    if (idHotKey < HOTKEY_NUMBERS || i >= 2 * NUMBERKEYS)
        return FALSE;
    if (HotKeys_IsRepeat(L'0' + (i % NUMBERKEYS + 1) % NUMBERKEYS))
        return TRUE;

    if (!NumberKeys_Get(i % NUMBERKEYS + 1, szPath, ARRAYSIZE(szPath)))
    {
        NumberKeys_GetKeyName(i % NUMBERKEYS + 1, szKey, ARRAYSIZE(szKey));
        VolumeBox_ShowWords(szKey, Str_Load(IDS_NUMBERFREE));
        return TRUE;
    }

    if (i >= NUMBERKEYS || !GoToWindow(szPath))
        Items_Start(NULL, szPath, FALSE);
    return TRUE;
}
