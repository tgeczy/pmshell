/*
 * FOLDERTALK.C
 *   Opening folders for other programs, on Windows XP.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include <ddeml.h>
#include "foldertalk.h"
#include "sysint.h"
#include "standin.h"
#include "util.h"

#define LINE_MAX    1024

/* shlwapi.dll of Windows XP has these by number only. */
#define ORD_LOCKSHARED      8
#define ORD_UNLOCKSHARED    9

typedef void *(WINAPI *LOCKSHAREDPROC)(HANDLE hData, DWORD dwProcessId);
typedef BOOL  (WINAPI *UNLOCKSHAREDPROC)(void *pvData);

static const WCHAR c_szService[] = L"Folders";
static const WCHAR c_szTopic[] = L"AppProperties";

/* Its window for search results, with what to search for beside it. */
static const WCHAR c_szSearch[] = L"::{e17d4fc0-5564-11d1-83f2-00a0c90dc849}";

static DWORD s_idTalk;
static HSZ s_hszService;
static HSZ s_hszTopic;

static BOOL IsShared(const WCHAR *psz)
{
    return psz[0] == L':' && psz[1] >= L'0' && psz[1] <= L'9';
}

BOOL FolderTalk_NameShared(const WCHAR *pszShared, WCHAR *pszOut, UINT cchOut)
{
    HMODULE hShlwapi = GetModuleHandleW(L"shlwapi.dll");
    LOCKSHAREDPROC pfnLock = (LOCKSHAREDPROC)(void *)GetProcAddress(hShlwapi, MAKEINTRESOURCEA(ORD_LOCKSHARED));
    UNLOCKSHAREDPROC pfnUnlock = (UNLOCKSHAREDPROC)(void *)GetProcAddress(hShlwapi, MAKEINTRESOURCEA(ORD_UNLOCKSHARED));
    const WCHAR *pszProcess;
    LPITEMIDLIST pidl = NULL;
    LPCITEMIDLIST pidlChild;
    IShellFolder *pFolder;
    STRRET strret;
    MEMORY_BASIC_INFORMATION mbi;
    void *pvData;
    BOOL fDone = FALSE;

    if (pfnLock == NULL || pfnUnlock == NULL || !IsShared(pszShared))
        return FALSE;

    pszProcess = StrChrW(pszShared + 1, L':');
    if (pszProcess == NULL)
        return FALSE;

    pvData = pfnLock((HANDLE)(INT_PTR)StrToIntW(pszShared + 1), (DWORD)StrToIntW(pszProcess + 1));
    if (pvData == NULL)
        return FALSE;
    if (VirtualQuery(pvData, &mbi, sizeof(mbi)) == sizeof(mbi) &&
        StandIn_IsWhole(pvData, (SIZE_T)((BYTE *)mbi.BaseAddress + mbi.RegionSize - (BYTE *)pvData)))
        pidl = ILClone((LPCITEMIDLIST)pvData);
    pfnUnlock(pvData);
    if (pidl == NULL)
        return FALSE;

    if (SUCCEEDED(SHBindToParent(pidl, &IID_IShellFolder, (void **)&pFolder, &pidlChild)))
    {
        fDone = SUCCEEDED(pFolder->lpVtbl->GetDisplayNameOf(pFolder, pidlChild, SHGDN_FORPARSING, &strret)) &&
            SUCCEEDED(StrRetToBufW(&strret, pidlChild, pszOut, cchOut)) && pszOut[0] != L'\0';
        pFolder->lpVtbl->Release(pFolder);
    }
    ILFree(pidl);
    return fDone;
}

/* The path between the quotes, or the name of what has no path. */
static BOOL GetPlace(const WCHAR *pszArguments, WCHAR *pszOut, UINT cchOut)
{
    const WCHAR *pszEnd;
    const WCHAR *pszShared;
    UINT cch;

    if (pszArguments[0] != L'"' || (pszEnd = StrChrW(pszArguments + 1, L'"')) == NULL)
        return FALSE;

    cch = (UINT)(pszEnd - pszArguments - 1);
    if (cch > 0)
    {
        if (cch >= cchOut)
            return FALSE;       /* cut short, it would be another folder */
        Str_Copy(pszOut, cch + 1, pszArguments + 1);
        return TRUE;
    }

    for (pszShared = pszEnd + 1; *pszShared == L',' || *pszShared == L' '; pszShared++)
        ;
    return g_sysint.NameSharedFolder(pszShared, pszOut, cchOut);
}

BOOL FolderTalk_Answer(const WCHAR *pszLine)
{
    static const struct { const WCHAR *pszWord; const WCHAR *pszStart; } c_aWords[] = {
        { L"[ViewFolder(", L"explorer.exe \"" },
        { L"[ExploreFolder(", L"explorer.exe /e,\"" },
        { L"[FindFolder(", NULL }
    };
    WCHAR szPlace[MAX_PATH];
    WCHAR szCommand[MAX_PATH + 32];
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aWords); i++)
    {
        int cch = lstrlenW(c_aWords[i].pszWord);

        if (StrCmpNIW(pszLine, c_aWords[i].pszWord, cch) != 0)
            continue;

        Str_Copy(szCommand, ARRAYSIZE(szCommand), L"explorer.exe ");
        if (c_aWords[i].pszStart == NULL)
        {
            Str_Cat(szCommand, ARRAYSIZE(szCommand), c_szSearch);
        }
        else
        {
            if (!GetPlace(pszLine + cch, szPlace, ARRAYSIZE(szPlace)))
                return FALSE;

            Str_Copy(szCommand, ARRAYSIZE(szCommand), c_aWords[i].pszStart);
            Str_Cat(szCommand, ARRAYSIZE(szCommand), szPlace);
            Str_Cat(szCommand, ARRAYSIZE(szCommand), L"\"");
        }
        return g_sysint.StartCommand(szCommand);
    }
    return FALSE;
}

/* The line comes in the letters of whoever asks: Unicode or not. */
static BOOL AnswerData(HDDEDATA hData)
{
    /* Together too much for the stack of a program without the C runtime. */
    static union { WCHAR sz[LINE_MAX]; char ach[LINE_MAX * sizeof(WCHAR)]; } line;
    static WCHAR szLine[LINE_MAX];
    DWORD cb;

    ZeroMemory(&line, sizeof(line));
    cb = DdeGetData(hData, (LPBYTE)&line, sizeof(line) - sizeof(WCHAR), 0);
    if (cb < 2)
        return FALSE;

    if (line.ach[1] == '\0')
        Str_Copy(szLine, ARRAYSIZE(szLine), line.sz);
    else if (MultiByteToWideChar(CP_ACP, 0, line.ach, -1, szLine, ARRAYSIZE(szLine)) == 0)
        return FALSE;

    /* Explorer's window may come to the front, although it was not PMShell that had the last key. */
    AllowSetForegroundWindow(ASFW_ANY);
    return FolderTalk_Answer(szLine);
}

static HDDEDATA CALLBACK TalkProc(UINT uType, UINT uFmt, HCONV hConv, HSZ hsz1, HSZ hsz2, HDDEDATA hData,
    ULONG_PTR dwData1, ULONG_PTR dwData2)
{
    UNREFERENCED_PARAMETER(uFmt);
    UNREFERENCED_PARAMETER(hConv);
    UNREFERENCED_PARAMETER(dwData1);
    UNREFERENCED_PARAMETER(dwData2);

    switch (uType)
    {
    case XTYP_CONNECT:
        return (HDDEDATA)(ULONG_PTR)(DdeCmpStringHandles(hsz1, s_hszTopic) == 0 &&
            DdeCmpStringHandles(hsz2, s_hszService) == 0);

    case XTYP_EXECUTE:
        return (HDDEDATA)(ULONG_PTR)(AnswerData(hData) ? DDE_FACK : DDE_FNOTPROCESSED);
    }
    return NULL;
}

void FolderTalk_Listen(BOOL fListen)
{
    if (!fListen)
    {
        if (s_idTalk != 0)
            DdeUninitialize(s_idTalk);
        s_idTalk = 0;
        return;
    }

    if (s_idTalk != 0 || DdeInitializeW(&s_idTalk, TalkProc,
            APPCLASS_STANDARD | CBF_FAIL_ADVISES | CBF_FAIL_POKES | CBF_FAIL_REQUESTS | CBF_SKIP_ALLNOTIFICATIONS,
            0) != DMLERR_NO_ERROR)
        return;

    s_hszService = DdeCreateStringHandleW(s_idTalk, c_szService, CP_WINUNICODE);
    s_hszTopic = DdeCreateStringHandleW(s_idTalk, c_szTopic, CP_WINUNICODE);
    DdeNameService(s_idTalk, s_hszService, NULL, DNS_REGISTER);
}
