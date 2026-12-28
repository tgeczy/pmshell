/*
 * APPWAIT.C
 *   Apps of the Microsoft Store that wait for a window.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "appwait.h"
#include "apphost.h"
#include "util.h"

#define MAX_PROGRAMS    1024
#define CCH_APPID       160
#define TICKS_AWAKE     2       /* one that only does some work in the background is marked so by then */
#define TICKS_LONG      25      /* 10 seconds; Windows gives an app that is waited for much longer */

/* What Windows says of a program, from Windows 8 on. */
#define PROGRAM_LIMITED 0x1000  /* PROCESS_QUERY_LIMITED_INFORMATION */
#define FLAG_FROZEN     0x10    /* closed, but kept for the next time */
#define FLAG_BACKGROUND 0x20    /* at work without a window, and wants none */

typedef struct PROGRAMINFO {
    SIZE_T    cb;
    ULONG_PTR aBasic[6];
    ULONG     fFlags;
} PROGRAMINFO;

typedef BOOL (WINAPI *PFNISIMMERSIVE)(HANDLE);
typedef LONG (WINAPI *PFNGETAPPID)(HANDLE, UINT32 *, WCHAR *);
typedef BOOL (WINAPI *PFNLIST)(DWORD *, DWORD, DWORD *);
typedef BOOL (WINAPI *PFNGETPATH)(HANDLE, DWORD, WCHAR *, DWORD *);
typedef LONG (WINAPI *PFNQUERYPROGRAM)(HANDLE, int, void *, ULONG, ULONG *);

static PFNISIMMERSIVE  s_pfnIsImmersive;
static PFNGETAPPID     s_pfnGetAppId;
static PFNQUERYPROGRAM s_pfnQueryProgram;
static PFNLIST         s_pfnList;
static PFNGETPATH      s_pfnGetPath;

typedef struct PROGRAM {
    DWORD id;
    BOOL  fApp;         /* it has the name of an app; others are not looked at again */
    BOOL  fTold;        /* it has been told of once */
    BOOL  fDone;        /* it has its window, or has been told of twice */
    UINT  cAwake;       /* times it was seen without a window */
} PROGRAM;

static PROGRAM  s_aPrograms[2][MAX_PROGRAMS];
static PROGRAM *s_pOld = s_aPrograms[0];
static PROGRAM *s_pNew = s_aPrograms[1];
static UINT     s_cOld;

static FARPROC GetProc(const WCHAR *pszModule, const char *pszName)
{
    return GetProcAddress(GetModuleHandleW(pszModule), pszName);
}

static BOOL CanLook(void)
{
    static int s_nCan = -1;

    if (s_nCan < 0)
    {
        s_pfnIsImmersive = (PFNISIMMERSIVE)(void *)GetProc(L"user32.dll", "IsImmersiveProcess");
        s_pfnGetAppId = (PFNGETAPPID)(void *)GetProc(L"kernel32.dll", "GetApplicationUserModelId");
        s_pfnList = (PFNLIST)(void *)GetProc(L"kernel32.dll", "K32EnumProcesses");
        s_pfnGetPath = (PFNGETPATH)(void *)GetProc(L"kernel32.dll", "QueryFullProcessImageNameW");
        s_pfnQueryProgram = (PFNQUERYPROGRAM)(void *)GetProc(L"ntdll.dll", "NtQueryInformationProcess");
        s_nCan = AppHost_IsThere() && s_pfnIsImmersive != NULL && s_pfnGetAppId != NULL &&
            s_pfnList != NULL && s_pfnGetPath != NULL && s_pfnQueryProgram != NULL;
    }

    return s_nCan;
}

/* The programs come in the same order each time, so the search begins where the last one ended. */
static const PROGRAM *FindOld(DWORD id)
{
    static UINT s_iNext;
    UINT c;

    for (c = 0; c < s_cOld; c++)
    {
        s_iNext = s_iNext + 1 < s_cOld ? s_iNext + 1 : 0;
        if (s_pOld[s_iNext].id == id)
            return &s_pOld[s_iNext];
    }

    return NULL;
}

static BOOL GetAppId(DWORD id, WCHAR *pszOut)
{
    HANDLE hProcess = OpenProcess(PROGRAM_LIMITED, FALSE, id);
    UINT32 cch = CCH_APPID;
    BOOL fGot;

    if (hProcess == NULL)
        return FALSE;

    fGot = s_pfnGetAppId(hProcess, &cch, pszOut) == ERROR_SUCCESS;
    CloseHandle(hProcess);
    return fGot;
}

/* One in this session that a window can be meant for. Asked once for each program. */
static BOOL IsApp(DWORD id)
{
    WCHAR szId[CCH_APPID];
    WCHAR szPath[MAX_PATH];
    DWORD cch = ARRAYSIZE(szPath);
    DWORD idMine, idTheirs;
    HANDLE hProcess;
    BOOL fGot;

    if (!ProcessIdToSessionId(GetCurrentProcessId(), &idMine) || !ProcessIdToSessionId(id, &idTheirs) ||
        idTheirs != idMine || !GetAppId(id, szId))
        return FALSE;

    hProcess = OpenProcess(PROGRAM_LIMITED, FALSE, id);
    if (hProcess == NULL)
        return FALSE;

    fGot = s_pfnGetPath(hProcess, 0, szPath, &cch);
    CloseHandle(hProcess);
    return fGot && !AppHost_IsHelper(PathFindFileNameW(szPath));
}

/* Neither frozen nor in the background, and not a desktop program that comes in a package. */
static BOOL IsAwake(DWORD id)
{
    HANDLE hProcess = OpenProcess(PROGRAM_LIMITED, FALSE, id);
    PROGRAMINFO info;
    BOOL fAwake;

    if (hProcess == NULL)
        return FALSE;

    ZeroMemory(&info, sizeof(info));
    info.cb = sizeof(info);
    fAwake = s_pfnQueryProgram(hProcess, 0, &info, sizeof(info), NULL) >= 0 &&
        (info.fFlags & (FLAG_FROZEN | FLAG_BACKGROUND)) == 0 && s_pfnIsImmersive(hProcess);
    CloseHandle(hProcess);
    return fAwake;
}

/* TRUE if it is time to tell of this one. */
static BOOL Look(PROGRAM *pp, APPHOSTSTATE state)
{
    UINT cLeast;

    if (!IsAwake(pp->id))
    {
        pp->fTold = pp->fDone = FALSE;
        pp->cAwake = 0;
        return FALSE;
    }

    if (pp->fDone)
        return FALSE;

    /* Asked for when the host was there already. */
    if (pp->cAwake == 0 && state == APPHOST_UP)
    {
        pp->fDone = TRUE;
        return FALSE;
    }

    pp->cAwake++;
    cLeast = pp->fTold ? TICKS_LONG : TICKS_AWAKE;
    return pp->cAwake >= cLeast && state != APPHOST_COMING;
}

BOOL AppWait_Find(WCHAR *pszApp, UINT cchApp, BOOL *pfLong)
{
    static BOOL  s_fLooked;
    static DWORD s_aIds[MAX_PROGRAMS];
    WCHAR szId[CCH_APPID];
    APPHOSTSTATE state;
    PROGRAM *pp;
    const PROGRAM *ppOld;
    DWORD cbIds;
    UINT i, cNew;
    BOOL fFound = FALSE;

    /* Several times a second, so this must cost next to nothing: a snapshot takes a hundred times as long. */
    if (!CanLook() || !s_pfnList(s_aIds, sizeof(s_aIds), &cbIds))
        return FALSE;

    state = AppHost_GetState();
    cNew = cbIds / sizeof(s_aIds[0]);
    for (i = 0; i < cNew; i++)
    {
        pp = &s_pNew[i];
        ppOld = FindOld(s_aIds[i]);
        if (ppOld != NULL)
        {
            *pp = *ppOld;
        }
        else
        {
            ZeroMemory(pp, sizeof(*pp));
            pp->id = s_aIds[i];
            pp->fApp = IsApp(pp->id);
            pp->fDone = !s_fLooked;     /* here before PMShell; nobody waits for it now */
        }

        if (pp->fApp && Look(pp, state) && !fFound && GetAppId(pp->id, szId))
        {
            *pfLong = pp->fDone = pp->fTold;
            pp->fTold = TRUE;
            fFound = TRUE;
            Str_Copy(pszApp, cchApp, L"shell:AppsFolder\\");
            Str_Cat(pszApp, cchApp, szId);
        }
    }

    s_pOld = s_pNew;
    s_pNew = s_pOld == s_aPrograms[0] ? s_aPrograms[1] : s_aPrograms[0];
    s_cOld = cNew;
    s_fLooked = TRUE;
    return fFound;
}
