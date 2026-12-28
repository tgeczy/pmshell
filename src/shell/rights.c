/*
 * RIGHTS.C
 *   What PMShell may do on this computer.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "rights.h"
#include "logon.h"
#include "util.h"

#include <sddl.h>

/* Of Windows Vista and later: TokenElevationType, and two of its values. */
#define TOKEN_ELEVATIONTYPE     18
#define ELEVATION_FULL          2
#define ELEVATION_LIMITED       3

/* 0 where there is no User Account Control, or it is off. */
static DWORD GetElevation(void)
{
    HANDLE hToken;
    DWORD dwType = 0;
    DWORD cb;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken))
        return 0;
    if (!GetTokenInformation(hToken, (TOKEN_INFORMATION_CLASS)TOKEN_ELEVATIONTYPE, &dwType, sizeof(dwType), &cb))
        dwType = 0;
    CloseHandle(hToken);
    return dwType;
}

static BOOL IsAdministrator(void)
{
    SID_IDENTIFIER_AUTHORITY sia = { SECURITY_NT_AUTHORITY };
    PSID psid;
    BOOL fIs = FALSE;

    if (!AllocateAndInitializeSid(&sia, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &psid))
        return FALSE;
    if (!CheckTokenMembership(NULL, psid, &fIs))
        fIs = FALSE;
    FreeSid(psid);
    return fIs;
}

RIGHTS Rights_Get(void)
{
    if (GetElevation() == ELEVATION_LIMITED)
        return RIGHTS_ONREQUEST;
    return IsAdministrator() ? RIGHTS_FULL : RIGHTS_NONE;
}

BOOL Rights_AreRaised(void)
{
    return GetElevation() == ELEVATION_FULL;
}

BOOL Rights_Enable(const WCHAR *pszPrivilege)
{
    TOKEN_PRIVILEGES tp;
    HANDLE hToken;
    BOOL fEnabled = FALSE;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken))
        return FALSE;

    if (LookupPrivilegeValueW(NULL, pszPrivilege, &tp.Privileges[0].Luid))
    {
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

        /* It reports success even when the account does not have the right. */
        fEnabled = AdjustTokenPrivileges(hToken, FALSE, &tp, 0, NULL, NULL) &&
            GetLastError() == ERROR_SUCCESS;
    }

    CloseHandle(hToken);
    return fEnabled;
}

BOOL Rights_GetUserSid(WCHAR *pszOut, UINT cchOut)
{
    union {
        TOKEN_USER tu;
        BYTE ab[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    } user;
    HANDLE hToken;
    WCHAR *psz;
    DWORD cb;
    BOOL fDone = FALSE;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken))
        return FALSE;
    if (GetTokenInformation(hToken, TokenUser, &user, sizeof(user), &cb) && ConvertSidToStringSidW(user.tu.User.Sid, &psz))
    {
        Str_Copy(pszOut, cchOut, psz);
        LocalFree(psz);
        fDone = TRUE;
    }
    CloseHandle(hToken);
    return fDone;
}

DWORD Rights_RunAsAdmin(const WCHAR *pszArgs)
{
    WCHAR szProgram[MAX_PATH];
    SHELLEXECUTEINFOW sei;
    DWORD dwResult = RIGHTS_REFUSED;
    HRESULT hr;

    if (!Logon_GetProgram(szProgram, ARRAYSIZE(szProgram)))
        return RIGHTS_REFUSED;
    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
    sei.hwnd = g_hwndFrame;
    sei.lpVerb = L"runas";
    sei.lpFile = szProgram;
    sei.lpParameters = pszArgs;
    sei.nShow = SW_SHOWNORMAL;

    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (ShellExecuteExW(&sei) && sei.hProcess != NULL)
    {
        WaitForSingleObject(sei.hProcess, INFINITE);
        if (!GetExitCodeProcess(sei.hProcess, &dwResult))
            dwResult = RIGHTS_REFUSED;
        CloseHandle(sei.hProcess);
    }
    if (SUCCEEDED(hr))
        CoUninitialize();
    return dwResult;
}
