/*
 * DESKS.C
 *   More than one desktop: sets of windows, of which one is on the screen.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "desks.h"
#include "actions.h"
#include "hotkeys.h"
#include "minimized.h"
#include "resource.h"
#include "settings.h"
#include "switcher.h"
#include "sysint.h"
#include "tasks.h"
#include "util.h"
#include "volumebox.h"

#define WINDOWS_FIRST   64      /* room for so many at first */
#define SHOWN_MS        300     /* a program that does not answer is not waited for */
#define HIDING_MS       500     /* so long after a change nobody but us decides what is in front */
#define SETTLE_MS       2000    /* what comes to the front so soon after a change belongs to the change */

/* The mark: the number of the desktop, and whether the window belongs in a list of open windows. */
#define MARK_DESK       0xFF
#define MARK_TASK       0x100
#define MARK_FRONT      0x200       /* it was in front when the user left */

static const WCHAR c_szMark[] = L"PMShell.Desk";

/* As long as it has to be: a window that is not in it would never be shown again. */
typedef struct WINLIST {
    HWND *phwnd;
    UINT c;
    UINT cRoom;
} WINLIST;

static UINT  s_cDesks = 1;
static UINT  s_nCurrent = 1;
static BOOL  s_fSettled;         /* the change before this one was a while ago */
static DWORD s_dwChanged;
static HWND  s_hwndTarget;       /* what came to the front then */
static BOOL  s_fKeys;            /* the keys are ours to take */
static BOOL  s_fHost;           /* what runs apps is there, or about to be */

UINT Desks_Count(void)
{
    return s_cDesks;
}

UINT Desks_Current(void)
{
    return s_nCurrent;
}

void Desks_GetText(WCHAR *pszOut, UINT cchOut)
{
    wnsprintfW(pszOut, (int)cchOut, Str_Load(IDS_DESKOF), s_nCurrent, s_cDesks);
}

/* ---- The windows ---- */

static UINT GetMark(HWND hwnd)
{
    return (UINT)(UINT_PTR)GetPropW(hwnd, c_szMark);
}

UINT Desks_GetOf(HWND hwnd)
{
    return hwnd == NULL || IsWindowVisible(hwnd) ? 0 : GetMark(hwnd) & MARK_DESK;
}

/* A dialog, and whatever else belongs to a window, goes where that goes. */
static BOOL BelongsToTask(HWND hwnd)
{
    for (; hwnd != NULL; hwnd = GetWindow(hwnd, GW_OWNER))
    {
        if (Tasks_IsTask(hwnd))
            return TRUE;
    }

    return FALSE;
}

/* FALSE if there is no memory left. */
static BOOL Add(WINLIST *pl, HWND hwnd)
{
    UINT cRoom = pl->cRoom != 0 ? pl->cRoom * 2 : WINDOWS_FIRST;
    HWND *phwnd;

    if (pl->c == pl->cRoom)
    {
        phwnd = (HWND *)Mem_Realloc(pl->phwnd, cRoom * sizeof(*phwnd));
        if (phwnd == NULL)
            return FALSE;
        pl->phwnd = phwnd;
        pl->cRoom = cRoom;
    }

    pl->phwnd[pl->c++] = hwnd;
    return TRUE;
}

/* One with a mark that is still to be seen is only slow to hide, unless it has had the time. */
static BOOL CALLBACK AddHere(HWND hwnd, LPARAM lParam)
{
    WINLIST *pl = (WINLIST *)lParam;

    if (GetMark(hwnd) != 0 && !s_fSettled)
        return TRUE;

    if (IsWindowVisible(hwnd) && GetWindowThreadProcessId(hwnd, NULL) != GetCurrentThreadId() && BelongsToTask(hwnd))
        return Add(pl, hwnd);
    return TRUE;
}

/* The one that is on its way elsewhere is not one of those that stay here. */
static void Drop(WINLIST *pl, HWND hwnd)
{
    UINT i;
    UINT c = 0;

    for (i = 0; i < pl->c; i++)
    {
        if (pl->phwnd[i] != hwnd)
            pl->phwnd[c++] = pl->phwnd[i];
    }
    pl->c = c;
}

static BOOL CALLBACK AddMarked(HWND hwnd, LPARAM lParam)
{
    WINLIST *pl = (WINLIST *)lParam;

    if (GetMark(hwnd) != 0)
        return Add(pl, hwnd);
    return TRUE;
}

/* The uppermost first. Hidden windows keep their place among the others. To be let go with Forget. */
static void List(WINLIST *pl, WNDENUMPROC pfn)
{
    ZeroMemory(pl, sizeof(*pl));
    EnumWindows(pfn, (LPARAM)pl);
}

static void Forget(WINLIST *pl)
{
    Mem_Free(pl->phwnd);
}

/*
 * The marks come first: whatever happens then, the windows can be found.
 * And a dialog is known by the window it belongs to, while that is there.
 */
static void Hide(WINLIST *pl, UINT nDesk, HWND hwndFront)
{
    UINT i;

    for (i = 0; i < pl->c; i++)
    {
        UINT uMark = nDesk | (Tasks_IsTask(pl->phwnd[i]) ? MARK_TASK : 0) |
            (pl->phwnd[i] == hwndFront ? MARK_FRONT : 0);

        if (!SetPropW(pl->phwnd[i], c_szMark, (HANDLE)(UINT_PTR)uMark))
            pl->phwnd[i] = NULL;
    }

    for (i = pl->c; i-- > 0;)
    {
        if (pl->phwnd[i] != NULL && !g_sysint.ShowOther(pl->phwnd[i], FALSE))
            RemovePropW(pl->phwnd[i], c_szMark);
    }
}

/*
 * nDesk is 0 for all of them. Returns the one that was in front, or else
 * the uppermost that is not minimized, or any, or NULL.
 */
static HWND Show(UINT nDesk)
{
    WINLIST list;
    HWND hwndTop = NULL;
    HWND hwndAny = NULL;
    HWND hwndFront = NULL;
    UINT i;

    List(&list, AddMarked);
    for (i = list.c; i-- > 0;)
    {
        HWND hwnd = list.phwnd[i];
        UINT uMark = GetMark(hwnd);

        if (nDesk != 0 && (uMark & MARK_DESK) != nDesk)
            continue;

        g_sysint.ShowOther(hwnd, TRUE);
        RemovePropW(hwnd, c_szMark);
        if (uMark & MARK_FRONT)
            hwndFront = hwnd;
        if (uMark & MARK_TASK)
        {
            hwndAny = hwnd;
            if (!IsIconic(hwnd))
                hwndTop = hwnd;
        }
    }

    Forget(&list);
    if (hwndFront != NULL)
        return hwndFront;
    return hwndTop != NULL ? hwndTop : hwndAny;
}

/* It is asked to show itself, and does so in its own time. */
static void BringToFront(HWND hwnd)
{
    DWORD dwStart = GetTickCount();

    /* If a dialog keeps it from being used, that is what gets the keyboard. */
    while ((!IsWindowVisible(hwnd) || (!IsWindowEnabled(hwnd) && !IsWindowVisible(GetLastActivePopup(hwnd)))) &&
        GetTickCount() - dwStart < SHOWN_MS)
        Sleep(5);
    g_sysint.SwitchTo(hwnd);
}

static void WatchFront(BOOL fWatch);

/* ---- Changing ---- */

static void TellHow(UINT idsHow)
{
    WCHAR szHow[64];

    wnsprintfW(szHow, ARRAYSIZE(szHow), Str_Load(idsHow), s_nCurrent, s_cDesks);
    VolumeBox_ShowWords(Str_Load(IDS_DESKWORD), szHow);
}

static void Tell(void)
{
    TellHow(IDS_DESKNUMBER);
}

/* There are more or fewer: the keys, the button and the watching are there only with more than one. */
static void Update(void)
{
    WatchFront(s_cDesks > 1);
    Desks_TakeKeys(s_fKeys);
    Actions_UpdateDesks();
    Minimized_LookSoon();
}

void Desks_GoTo(UINT nDesk, HWND hwnd)
{
    Desks_GoFrom(g_sysint.GetFront(), nDesk, hwnd);
}

void Desks_GoFrom(HWND hwndFront, UINT nDesk, HWND hwnd)
{
    WINLIST list;
    HWND hwndTop;

    if (nDesk == 0 || nDesk > s_cDesks)
        return;

    if (nDesk == s_nCurrent)
    {
        Tell();
        return;
    }

    /* The new ones first, or Windows would bring one of the old ones to the front after the other. */
    s_fSettled = GetTickCount() - s_dwChanged > SETTLE_MS;
    s_dwChanged = GetTickCount();
    List(&list, AddHere);
    Drop(&list, hwnd);
    hwndTop = Show(nDesk);
    if (hwnd == NULL || !IsWindow(hwnd))
        hwnd = hwndTop != NULL ? hwndTop : g_hwndFrame;
    s_hwndTarget = hwnd;
    BringToFront(hwnd);
    Hide(&list, s_nCurrent, hwndFront);
    Forget(&list);
    s_dwChanged = GetTickCount();

    s_nCurrent = nDesk;
    Actions_UpdateDesks();
    Minimized_LookSoon();
    Tell();
}

void Desks_SwitchTo(HWND hwnd)
{
    UINT nDesk = Desks_GetOf(hwnd);

    if (nDesk != 0)
        Desks_GoTo(nDesk, hwnd);
    else
        g_sysint.SwitchTo(hwnd);
}

void Desks_New(void)
{
    Desks_NewFrom(g_sysint.GetFront());
}

void Desks_NewFrom(HWND hwndFront)
{
    if (s_cDesks >= (UINT)g_settings.nDesksMost)
    {
        TellHow(IDS_DESKFULL);
        return;
    }

    s_cDesks++;
    Desks_GoFrom(hwndFront, s_cDesks, NULL);
    Update();
}

void Desks_Step(int nStep)
{
    Desks_GoTo((s_nCurrent - 1 + s_cDesks + (UINT)nStep) % s_cDesks + 1, NULL);
}

/* The windows of this one stay where they are, and those of the other one come to them. */
void Desks_Close(void)
{
    WINLIST list;
    UINT uMark;
    UINT i;

    /* Its list of the desktops would be out of date. */
    Switcher_Cancel();

    if (s_cDesks > 1)
    {
        s_dwChanged = GetTickCount();
        Show(s_nCurrent > 1 ? s_nCurrent - 1 : 2);

        /* Those after it move up. */
        List(&list, AddMarked);
        for (i = 0; i < list.c; i++)
        {
            uMark = GetMark(list.phwnd[i]);
            if ((uMark & MARK_DESK) > s_nCurrent)
                SetPropW(list.phwnd[i], c_szMark, (HANDLE)(UINT_PTR)(uMark - 1));
        }
        Forget(&list);

        s_cDesks--;
        if (s_nCurrent > 1)
            s_nCurrent--;
        Update();
    }

    Tell();
}

void Desks_LimitTo(UINT cMost)
{
    WINLIST list;
    UINT i;

    if (cMost == 0 || s_cDesks <= cMost)
        return;

    List(&list, AddMarked);
    for (i = 0; i < list.c; i++)
    {
        UINT uMark = GetMark(list.phwnd[i]);

        if ((uMark & MARK_DESK) > cMost)
            SetPropW(list.phwnd[i], c_szMark, (HANDLE)(UINT_PTR)((uMark & MARK_TASK) | cMost));
    }
    Forget(&list);

    s_cDesks = cMost;
    s_nCurrent = min(s_nCurrent, cMost);
    if (s_nCurrent == cMost)
    {
        s_dwChanged = GetTickCount();
        Show(cMost);
    }
    Update();
}

void Desks_ShowAll(void)
{
    BOOL fHadMore = s_cDesks > 1;

    Show(0);
    s_cDesks = s_nCurrent = 1;
    if (fHadMore)
        Update();
}

/* ---- For the lists ---- */

UINT Desks_ListAway(HWND *phwnd, UINT cMax)
{
    WINLIST list;
    UINT c = 0;
    UINT nDesk;
    UINT i;

    if (s_cDesks < 2)
        return 0;

    List(&list, AddMarked);
    for (nDesk = 1; nDesk <= s_cDesks; nDesk++)
    {
        for (i = 0; i < list.c && c < cMax; i++)
        {
            if (Desks_GetOf(list.phwnd[i]) == nDesk && (GetMark(list.phwnd[i]) & MARK_TASK))
                phwnd[c++] = list.phwnd[i];
        }
    }

    Forget(&list);
    return c;
}

/*
 * Settings, or a program that is started a second time, brings the window it
 * has to the front, and does not know that it is hidden: the keyboard would
 * be in a window nobody sees. A question of a hidden window, whether to save
 * for example, shows itself, but belongs over there.
 */
void Desks_OnFront(HWND hwnd)
{
    HWND hwndAway;

    /* It is told of later, and may be out of date. */
    if (s_cDesks < 2 || hwnd == NULL || hwnd != g_sysint.GetFront())
        return;

    for (hwndAway = hwnd; hwndAway != NULL; hwndAway = GetWindow(hwndAway, GW_OWNER))
    {
        if (Desks_GetOf(hwndAway) != 0)
        {
            /* While they are hidden one by one, Windows may put the next of them in front for a moment. */
            if (GetTickCount() - s_dwChanged < HIDING_MS && s_hwndTarget != NULL && IsWindow(s_hwndTarget))
            {
                g_sysint.SwitchTo(s_hwndTarget);
                return;
            }

            Desks_GoTo(Desks_GetOf(hwndAway), hwnd);
            return;
        }
    }

    /* One that has shown itself is on this desktop now. */
    if (GetTickCount() - s_dwChanged > SETTLE_MS && IsWindowVisible(hwnd))
        RemovePropW(hwnd, c_szMark);
}

static void CALLBACK FrontProc(HWINEVENTHOOK hHook, DWORD dwEvent, HWND hwnd, LONG idObject, LONG idChild,
    DWORD idThread, DWORD dwTime)
{
    (void)hHook; (void)dwEvent; (void)idObject; (void)idChild; (void)idThread; (void)dwTime;
    Desks_OnFront(hwnd);
}

static void WatchFront(BOOL fWatch)
{
    static HWINEVENTHOOK s_hHook;

    if (fWatch && s_hHook == NULL)
    {
        s_hHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, FrontProc, 0, 0,
            WINEVENT_OUTOFCONTEXT);
    }
    else if (!fWatch && s_hHook != NULL)
    {
        UnhookWinEvent(s_hHook);
        s_hHook = NULL;
    }
}

/* ---- The keys ---- */

/* For Windows+Ctrl+Alt "new" is another key: D is taken by a program for Mastodon that is used without a window. */
static const struct {
    int  id;
    UINT avkKey[DESKKEYS_COUNT];
    BOOL fAlways;
} c_aKeys[] = {
    { HOTKEY_DESKNEW,   { 0, 'D',      VK_F3,    'D' },      TRUE },       /* stays the first */
    { HOTKEY_DESKLEFT,  { 0, VK_LEFT,  VK_LEFT,  VK_LEFT },  FALSE },
    { HOTKEY_DESKRIGHT, { 0, VK_RIGHT, VK_RIGHT, VK_RIGHT }, FALSE },
    { HOTKEY_DESKCLOSE, { 0, VK_F4,    VK_F4,    VK_F4 },    FALSE },
};

/* Windows+Shift with the arrows is Windows' own, and Windows+Alt, also with Shift, belongs to those programs too. */
static const UINT c_afModifiers[DESKKEYS_COUNT] = {
    0, MOD_WIN | MOD_CONTROL | MOD_NOREPEAT, MOD_WIN | MOD_CONTROL | MOD_ALT | MOD_NOREPEAT,
    MOD_WIN | MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT
};

static void AddKeyName(WCHAR *pszOut, UINT cchOut, int nKeys, UINT vkKey)
{
    WCHAR szKey[32] = L"";
    LONG lKey = (LONG)(MapVirtualKeyW(vkKey, 0) << 16);

    /* The arrows between the letters and the numbers, not those on the numbers. */
    if (vkKey == VK_LEFT || vkKey == VK_RIGHT)
        lKey |= 1L << 24;
    GetKeyNameTextW(lKey, szKey, ARRAYSIZE(szKey));

    if (pszOut[0] != L'\0')
        Str_Cat(pszOut, cchOut, L", ");
    Str_Cat(pszOut, cchOut, Str_Load(IDS_DESKKEYS_NONE + (UINT)nKeys));
    Str_Cat(pszOut, cchOut, L"+");
    Str_Cat(pszOut, cchOut, szKey);
}

UINT Desks_GetNewKey(void)
{
    return c_aKeys[0].avkKey[g_settings.nDeskKeys];
}

void Desks_TakeKeys(BOOL fTake)
{
    static int  s_nTaken;               /* the modifiers of those that are taken */
    static BOOL s_afTaken[ARRAYSIZE(c_aKeys)];
    static BOOL s_afTold[ARRAYSIZE(c_aKeys)];
    WCHAR szHeld[256] = L"";
    int nKeys = fTake && g_settings.nDesksMost > 1 ? g_settings.nDeskKeys : DESKKEYS_NONE;
    UINT i;

    s_fKeys = fTake;
    for (i = 0; i < ARRAYSIZE(c_aKeys); i++)
    {
        BOOL fNeeded = nKeys != DESKKEYS_NONE && (c_aKeys[i].fAlways || s_cDesks > 1);
        BOOL fWanted = fNeeded || (s_fHost && nKeys == DESKKEYS_WINCTRL);

        if (nKeys != s_nTaken)
            s_afTold[i] = FALSE;
        if (s_afTaken[i] && (!fWanted || nKeys != s_nTaken))
        {
            g_sysint.TakeHotKey(c_aKeys[i].id, c_afModifiers[s_nTaken], c_aKeys[i].avkKey[s_nTaken], FALSE);
            s_afTaken[i] = FALSE;
        }
        if (!fWanted || s_afTaken[i])
            continue;

        s_afTaken[i] = g_sysint.TakeHotKey(c_aKeys[i].id, c_afModifiers[nKeys], c_aKeys[i].avkKey[nKeys], TRUE);
        if (!s_afTaken[i] && fNeeded && !s_afTold[i])
        {
            s_afTold[i] = TRUE;
            AddKeyName(szHeld, ARRAYSIZE(szHeld), nKeys, c_aKeys[i].avkKey[nKeys]);
        }
    }

    s_nTaken = nKeys;
    if (szHeld[0] != L'\0')
        HotKeys_TellHeld(szHeld);
}

void Desks_HoldKeys(BOOL fHost)
{
    s_fHost = fHost;
    Desks_TakeKeys(s_fKeys);
}

void Desks_RetryKeys(void)
{
    if (s_fKeys && s_cDesks > 1)
        Desks_TakeKeys(TRUE);
}

/* ---- The menu ---- */

enum { MENU_NEW = 100, MENU_CLOSE, MENU_TASKS };

void Desks_GetLine(UINT nDesk, WCHAR *pszOut, UINT cchOut)
{
    WINLIST list;
    UINT c = 0;
    UINT i;

    List(&list, AddMarked);
    for (i = 0; i < list.c; i++)
        c += Desks_GetOf(list.phwnd[i]) == nDesk && (GetMark(list.phwnd[i]) & MARK_TASK);
    Forget(&list);

    if (nDesk == s_nCurrent)
        wnsprintfW(pszOut, (int)cchOut, Str_Load(IDS_DESKHERE), nDesk);
    else
        wnsprintfW(pszOut, (int)cchOut, Str_Load(c == 1 ? IDS_DESKWINDOW : IDS_DESKWINDOWS), nDesk, c);
}

void Desks_AskMenu(void)
{
    HMENU hMenu = CreatePopupMenu();
    WCHAR szLine[64];
    UINT nChoice;
    UINT n;

    if (hMenu == NULL)
        return;

    AppendMenuW(hMenu, MF_STRING, MENU_TASKS, Str_Load(IDS_DESKTASKS));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    for (n = 1; n <= s_cDesks; n++)
    {
        Desks_GetLine(n, szLine, ARRAYSIZE(szLine));
        AppendMenuW(hMenu, MF_STRING | (n == s_nCurrent ? MF_CHECKED : 0), n, szLine);
    }
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING | (s_cDesks >= (UINT)g_settings.nDesksMost ? MF_GRAYED : 0), MENU_NEW, Str_Load(IDS_DESKNEW));
    AppendMenuW(hMenu, MF_STRING | (s_cDesks < 2 ? MF_GRAYED : 0), MENU_CLOSE, Str_Load(IDS_DESKCLOSE));

    nChoice = g_sysint.AskMenu(hMenu, g_hwndFrame);
    DestroyMenu(hMenu);

    if (nChoice == MENU_TASKS)
        Switcher_Step(1, TRUE);
    else if (nChoice == MENU_NEW)
        Desks_New();
    else if (nChoice == MENU_CLOSE)
        Desks_Close();
    else if (nChoice != 0)
        Desks_GoTo(nChoice, NULL);
}
