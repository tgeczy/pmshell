/*
 * SETFIND.C
 *   The settings of Windows for the Find box.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "setfind.h"
#include "apphost.h"
#include "apps.h"
#include "parcel.h"
#include "setclassic.h"
#include "setmodern.h"
#include "sysint.h"
#include "util.h"

typedef struct READING {
    SETLIST *psl;
    HWND     hwndTold;
    HDESK    hDesk;
    BOOL     fModern;
} READING;

static SETLIST *s_pList;

/* Written by the thread only if what it has read cannot be handed over. */
static volatile LONG s_fReading;
static DWORD s_dwBegan;

/* They were given back while they were on their way. */
static BOOL s_fUnwanted;

/* ---- Reading ---- */

void SetFind_Read(SETLIST *psl, BOOL fModern)
{
    /* First: of two with one name this is the one that stays, and where Windows has both it opens this one anyway. */
    if (fModern)
        SetModern_Read(psl);
    SetClassic_Read(psl);
}

static DWORD WINAPI ReadThread(void *pv)
{
    READING reading = *(READING *)pv;

    Mem_Free(pv);

    /* Only a thread of the same desktop may write to a window; before COM, which makes one of its own. */
    SetThreadDesktop(reading.hDesk);
    if (SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)))
    {
        g_sysint.ReadSettings(reading.psl, reading.fModern);
        CoUninitialize();
    }

    /* Also an empty list: somebody may be waiting to hear that there is nothing. */
    if (!Parcel_Post(reading.hwndTold, WM_SETTINGSREAD, 0, reading.psl))
    {
        SetList_Free(reading.psl);
        InterlockedExchange(&s_fReading, FALSE);
    }
    return 0;
}

static READING *MakeReading(void)
{
    READING *pr = Mem_Alloc(sizeof(*pr));
    SETLIST *psl = Mem_Alloc(sizeof(*psl));

    if (pr == NULL || psl == NULL)
    {
        Mem_Free(pr);
        Mem_Free(psl);
        return NULL;
    }

    pr->psl = psl;
    pr->hwndTold = g_hwndFrame;
    pr->hDesk = GetThreadDesktop(GetCurrentThreadId());
    pr->fModern = Apps_CanOpen();
    return pr;
}

void SetFind_Begin(void)
{
    READING *pr;
    HANDLE hThread;

    s_fUnwanted = FALSE;
    if (s_pList != NULL || s_fReading || (pr = MakeReading()) == NULL)
        return;

    InterlockedExchange(&s_fReading, TRUE);
    s_dwBegan = GetTickCount();
    hThread = CreateThread(NULL, 0, ReadThread, pr, 0, NULL);
    if (hThread != NULL)
    {
        CloseHandle(hThread);
        return;
    }

    InterlockedExchange(&s_fReading, FALSE);
    SetList_Free(pr->psl);
    Mem_Free(pr);
}

BOOL SetFind_IsReading(void)
{
    return s_fReading && !s_fUnwanted && GetTickCount() - s_dwBegan < SETFIND_MOST_MS;
}

BOOL SetFind_OnRead(void *pvList)
{
    if (pvList == NULL)
        return FALSE;

    InterlockedExchange(&s_fReading, FALSE);
    SetList_Free(s_pList);
    s_pList = (SETLIST *)pvList;
    if (s_fUnwanted)
        SetFind_Free();
    return TRUE;
}

const SETLIST *SetFind_Get(void)
{
    return s_pList;
}

void SetFind_Free(void)
{
    s_fUnwanted = s_fReading;
    SetList_Free(s_pList);
    s_pList = NULL;
}

/* ---- One setting ---- */

static BOOL IsModern(const WCHAR *pszPath)
{
    return StrCmpNIW(pszPath, APP_SETTINGS, lstrlenW(APP_SETTINGS)) == 0;
}

BOOL SetFind_IsSetting(const WCHAR *pszPath)
{
    return IsModern(pszPath) || SetList_FindByPath(s_pList, pszPath) != NULL;
}

BOOL SetFind_Open(HWND hwndOwner, const WCHAR *pszPath)
{
    const SETTING *ps;
    LPITEMIDLIST pidl;
    BOOL fOpened;

    /* Settings does not run as administrator, nor minimized. */
    if (IsModern(pszPath))
        return Apps_OpenIfApp(pszPath) || g_sysint.Launch(hwndOwner, pszPath, LAUNCH_NORMAL);

    /* A copy: while it opens, messages come in, and the list may go. */
    ps = SetList_FindByPath(s_pList, pszPath);
    pidl = ps != NULL && ps->pidl != NULL ? ILClone((LPCITEMIDLIST)ps->pidl) : NULL;
    if (pidl == NULL)
        return FALSE;

    fOpened = g_sysint.OpenSetting(hwndOwner, pszPath, pidl);
    ILFree(pidl);
    return fOpened;
}

/* Those of Settings have pictures only in a font, so they all have that of Settings itself. */
static int GetModernIcon(void)
{
    static int s_iIcon;

    if (s_iIcon == 0)
        s_iIcon = Apps_GetIconIndex(
            L"shell:AppsFolder\\windows.immersivecontrolpanel_cw5n1h2txyewy!microsoft.windows.immersivecontrolpanel");
    if (s_iIcon == 0)
        s_iIcon = Apps_GetIconIndex(L"::{5399E694-6CE5-4D6C-8FCE-1D8870FDCBA0}");   /* the Control Panel */
    return s_iIcon;
}

int SetFind_GetIcon(const WCHAR *pszPath)
{
    const SETTING *ps;
    SHFILEINFOW sfi;

    if (IsModern(pszPath))
        return GetModernIcon();

    ps = SetList_FindByPath(s_pList, pszPath);
    if (ps == NULL || ps->pidl == NULL || !SHGetFileInfoW((const WCHAR *)ps->pidl, 0, &sfi, sizeof(sfi),
        SHGFI_PIDL | SHGFI_SYSICONINDEX | SHGFI_SMALLICON))
        return 0;
    return sfi.iIcon;
}
