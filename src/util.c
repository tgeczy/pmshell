/*
 * UTIL.C
 *   Small helpers: memory, strings, paths, windows and message boxes.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "util.h"
#include "sysint.h"

#include <tlhelp32.h>

#define STR_BUFFERS     4
#define STR_BUFFER_CCH  6144

void *Mem_Alloc(SIZE_T cb)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cb);
}

void *Mem_Realloc(void *pv, SIZE_T cb)
{
    if (pv == NULL)
        return Mem_Alloc(cb);

    return HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, pv, cb);
}

void Mem_Free(void *pv)
{
    if (pv != NULL)
        HeapFree(GetProcessHeap(), 0, pv);
}

void Str_Copy(WCHAR *pszDest, UINT cchDest, const WCHAR *pszSrc)
{
    if (cchDest > 0)
        lstrcpynW(pszDest, pszSrc, (int)cchDest);
}

void Str_Cat(WCHAR *pszDest, UINT cchDest, const WCHAR *pszSrc)
{
    UINT cchUsed = (UINT)lstrlenW(pszDest);

    if (cchUsed < cchDest)
        Str_Copy(pszDest + cchUsed, cchDest - cchUsed, pszSrc);
}

WCHAR *Str_Dup(const WCHAR *psz)
{
    UINT cch = (UINT)lstrlenW(psz) + 1;
    WCHAR *pszNew = Mem_Alloc(cch * sizeof(WCHAR));

    if (pszNew != NULL)
        Str_Copy(pszNew, cch, psz);

    return pszNew;
}

const WCHAR *Str_Load(UINT ids)
{
    static WCHAR s_szBuffers[STR_BUFFERS][STR_BUFFER_CCH];
    static UINT  s_iNext;
    WCHAR *psz = s_szBuffers[s_iNext];

    s_iNext = (s_iNext + 1) % STR_BUFFERS;

    if (LoadStringW(g_hInst, ids, psz, STR_BUFFER_CCH) == 0)
        psz[0] = L'\0';

    return psz;
}

void Str_Underline(WCHAR *pszOut, UINT cchOut, const WCHAR *pszName, WCHAR chKey)
{
    WCHAR szKey[2];
    const WCHAR *pszKey;
    UINT cch = 0;

    szKey[0] = chKey;
    szKey[1] = L'\0';
    pszKey = chKey != L'\0' ? StrStrIW(pszName, szKey) : NULL;

    for (; *pszName != L'\0' && cch + 2 < cchOut; pszName++)
    {
        /* One that is part of the name is written twice. */
        if (pszName == pszKey || *pszName == L'&')
            pszOut[cch++] = L'&';
        pszOut[cch++] = *pszName;
    }

    pszOut[cch] = L'\0';
}

BOOL Path_Expand(const WCHAR *psz, WCHAR *pszOut, UINT cchOut)
{
    DWORD cch = ExpandEnvironmentStringsW(psz, pszOut, cchOut);

    if (cch > 0 && cch <= cchOut)
        return TRUE;
    pszOut[0] = L'\0';
    return FALSE;
}

BOOL Path_Join(WCHAR *pszOut, UINT cchOut, const WCHAR *pszDir, const WCHAR *pszName)
{
    UINT cchDir = (UINT)lstrlenW(pszDir);
    UINT cchName = (UINT)lstrlenW(pszName);
    BOOL fFits;

    Str_Copy(pszOut, cchOut, pszDir);

    if (cchName == 0)
        return cchDir < cchOut;

    if (pszOut[0] != L'\0' && pszOut[lstrlenW(pszOut) - 1] != L'\\')
    {
        Str_Cat(pszOut, cchOut, L"\\");
        cchDir++;
    }

    fFits = cchDir + cchName < cchOut;
    Str_Cat(pszOut, cchOut, pszName);
    return fFits;
}

BOOL Path_IsValidName(WCHAR *pszName)
{
    int cch;

    StrTrimW(pszName, L" \t");
    cch = lstrlenW(pszName);

    if (cch == 0 || pszName[cch - 1] == L'.')
        return FALSE;

    return StrPBrkW(pszName, L"\\/:*?\"<>|") == NULL;
}

const WCHAR *Path_SplitCommand(const WCHAR *pszCommand, WCHAR *pszProgram, UINT cchProgram)
{
    const WCHAR *pszArgs = L"";

    Str_Copy(pszProgram, cchProgram, pszCommand);

    if (!PathFileExistsW(pszProgram))
    {
        pszArgs = PathGetArgsW(pszCommand);
        PathRemoveArgsW(pszProgram);
    }

    PathUnquoteSpacesW(pszProgram);
    return pszArgs;
}

void Window_GetProgram(HWND hwnd, WCHAR *pszOut, UINT cchOut)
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
            break;
        }
    }

    CloseHandle(hSnapshot);
}

typedef BOOL (WINAPI *CHANGEFILTERPROC)(HWND hwnd, UINT uMsg, DWORD dwAction, void *pv);

#define ALLOW_MESSAGE   1       /* MSGFLT_ALLOW */

void Window_LetEveryoneIn(HWND hwnd)
{
    CHANGEFILTERPROC pfnChangeFilter = (CHANGEFILTERPROC)(void *)GetProcAddress(
        GetModuleHandleW(L"user32.dll"), "ChangeWindowMessageFilterEx");

    if (pfnChangeFilter != NULL)
        pfnChangeFilter(hwnd, WM_COPYDATA, ALLOW_MESSAGE, NULL);
}

int Msg_ShowThree(HWND hwndOwner, UINT idsText, const WCHAR *pszArg1, const WCHAR *pszArg2, const WCHAR *pszArg3,
    UINT uFlags)
{
    static WCHAR s_szText[STR_BUFFER_CCH + 2 * MAX_PATH];
    const WCHAR *pszFormat = Str_Load(idsText);
    const WCHAR *pszTitle = Str_Load(IDS_APPTITLE);

    wnsprintfW(s_szText, ARRAYSIZE(s_szText), pszFormat,
        pszArg1 ? pszArg1 : L"", pszArg2 ? pszArg2 : L"", pszArg3 ? pszArg3 : L"");

    return g_sysint.ShowMessage(hwndOwner, s_szText, pszTitle, uFlags);
}

int Msg_Show(HWND hwndOwner, UINT idsText, const WCHAR *pszArg1, const WCHAR *pszArg2, UINT uFlags)
{
    return Msg_ShowThree(hwndOwner, idsText, pszArg1, pszArg2, NULL, uFlags);
}

void Menu_FormatEntry(UINT nDigit, const WCHAR *pszName, WCHAR *pszOut, UINT cchOut)
{
    UINT cch;

    pszOut[0] = L'\0';
    /* The tenth has the key 0, as on the keyboard. */
    if (nDigit == 10)
        Str_Copy(pszOut, cchOut, L"1&0 ");
    else if (nDigit != 0)
        wnsprintfW(pszOut, (int)cchOut, L"&%u ", nDigit);

    for (cch = (UINT)lstrlenW(pszOut); *pszName != L'\0' && cch + 2 < cchOut; pszName++)
    {
        if (*pszName == L'&')
            pszOut[cch++] = L'&';
        pszOut[cch++] = *pszName;
    }
    pszOut[cch] = L'\0';
}

HMODULE Library_LoadSystem(const WCHAR *pszName)
{
    WCHAR szFolder[MAX_PATH];
    WCHAR szPath[MAX_PATH];

    if (GetSystemDirectoryW(szFolder, ARRAYSIZE(szFolder)) == 0 ||
        !Path_Join(szPath, ARRAYSIZE(szPath), szFolder, pszName))
        return NULL;
    return LoadLibraryW(szPath);
}

BOOL Windows_IsAtLeast(DWORD dwMajor, DWORD dwMinor)
{
    DWORD dwVersion = GetVersion();
    DWORD dwHas = MAKELONG(HIBYTE(LOWORD(dwVersion)), LOBYTE(LOWORD(dwVersion)));

    return dwHas >= (DWORD)MAKELONG(dwMinor, dwMajor);
}
