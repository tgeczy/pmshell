/*
 * CRASH.C
 *   A PMShell that crashes in place of Explorer starts the next one.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "crash.h"
#include "frame.h"
#include "logon.h"
#include "notify.h"
#include "settings.h"
#include "util.h"
#include "version.h"

#define SOON_MS     60000
#define GONE_MS     10000

/* "+" if it was the second, the number of the crashed process, and "c" as in Crash_WasChosen, for the next one. */
static const WCHAR c_szVariable[] = L"PMSHELL_CRASHED";

static int   s_nBefore;         /* CRASH_*: why this one was started */
static BOOL  s_fWasChosen;      /* what that one said */
static BOOL  s_fChosen;
static DWORD s_dwBegan;
static WCHAR s_szProgram[MAX_PATH];
static WCHAR s_szLine[MAX_PATH + 16];
static WCHAR s_szReport[MAX_PATH];
static LONG  s_cCrashes;

int Crash_LookBack(void)
{
    WCHAR szValue[32];
    DWORD idOld;
    HANDLE hOld;
    DWORD cch = GetEnvironmentVariableW(c_szVariable, szValue, ARRAYSIZE(szValue));

    s_nBefore = CRASH_NONE;
    s_fWasChosen = FALSE;
    if (cch == 0 || cch >= ARRAYSIZE(szValue))
        return CRASH_NONE;

    /* Programs started from here have nothing to do with it. */
    SetEnvironmentVariableW(c_szVariable, NULL);
    s_nBefore = szValue[0] == L'+' ? CRASH_AGAIN : CRASH_ONCE;

    s_fWasChosen = StrChrW(szValue, L'c') != NULL;

    /* Its window is still there until it has ended, and would be taken for a PMShell that runs. */
    idOld = (DWORD)StrToIntW(szValue[0] == L'+' ? szValue + 1 : szValue);
    hOld = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, idOld);
    if (hOld != NULL)
    {
        if (WaitForSingleObject(hOld, GONE_MS) == WAIT_TIMEOUT)
        {
            DWORD idOwner = 0;

            /* Not another program that has got its number since. */
            GetWindowThreadProcessId(Frame_Find(), &idOwner);
            if (idOwner == idOld && TerminateProcess(hOld, 1))
                WaitForSingleObject(hOld, GONE_MS);
        }
        CloseHandle(hOld);
    }
    return s_nBefore;
}

BOOL Crash_WasChosen(void)
{
    return s_fWasChosen;
}

void Crash_SetChosen(BOOL fChosen)
{
    s_fChosen = fChosen;
}

int Crash_Judge(DWORD msUp)
{
    return s_nBefore != CRASH_NONE && msUp < SOON_MS ? CRASH_AGAIN : CRASH_ONCE;
}

/* A line about the last crash beside the settings: what and where, nothing about the user. */
static void Report(const EXCEPTION_RECORD *per)
{
    WCHAR szModule[MAX_PATH] = L"?";
    char szLine[256];
    HMODULE hModule = NULL;
    HANDLE hFile;
    DWORD cbDone;
    SYSTEMTIME st;
    int cb;

    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        (LPCWSTR)per->ExceptionAddress, &hModule))
        GetModuleFileNameW(hModule, szModule, ARRAYSIZE(szModule));

    GetLocalTime(&st);
    cb = wnsprintfA(szLine, ARRAYSIZE(szLine), "%04u-%02u-%02u %02u:%02u PMShell %s: %08lX in %.60S at %lX\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, VER_STRING, per->ExceptionCode,
        PathFindFileNameW(szModule), (DWORD)((BYTE *)per->ExceptionAddress - (BYTE *)hModule));

    hFile = CreateFileW(s_szReport, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile != INVALID_HANDLE_VALUE)
    {
        if (cb > 0)
            WriteFile(hFile, szLine, (DWORD)cb, &cbDone, NULL);
        CloseHandle(hFile);
    }
}

/* Little may work any more: everything it needs is ready, and the report comes last. */
static LONG WINAPI OnCrash(EXCEPTION_POINTERS *pep)
{
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    WCHAR szValue[32];
    UINT uExitCode = pep->ExceptionRecord->ExceptionCode;

    /* Another thread as well, or this one once more. */
    if (InterlockedIncrement(&s_cCrashes) > 1)
    {
        Sleep(GONE_MS / 2);
        return EXCEPTION_EXECUTE_HANDLER;
    }

    wnsprintfW(szValue, ARRAYSIZE(szValue), L"%s%u%s",
        Crash_Judge(GetTickCount() - s_dwBegan) == CRASH_AGAIN ? L"+" : L"", GetCurrentProcessId(), s_fChosen ? L"c" : L"");
    SetEnvironmentVariableW(c_szVariable, szValue);

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    if (CreateProcessW(s_szProgram, s_szLine, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    {
        AllowSetForegroundWindow(pi.dwProcessId);

        /* With any other one Windows XP would start Explorer too. */
        uExitCode = 1;
    }

    Report(pep->ExceptionRecord);
    TerminateProcess(GetCurrentProcess(), uExitCode);
    return EXCEPTION_EXECUTE_HANDLER;
}

void Crash_Watch(void)
{
    s_dwBegan = GetTickCount();
    GetModuleFileNameW(NULL, s_szProgram, ARRAYSIZE(s_szProgram));
    wnsprintfW(s_szLine, ARRAYSIZE(s_szLine), L"\"%s\" %s", s_szProgram, LOGON_SHELLSWITCH);
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT, s_szReport)))
        Str_Cat(s_szReport, ARRAYSIZE(s_szReport), L"\\PMShell\\crash.txt");

    SetErrorMode(SetErrorMode(0) | SEM_NOGPFAULTERRORBOX);
    SetUnhandledExceptionFilter(OnCrash);
}

void Crash_Tell(void)
{
    if (s_nBefore == CRASH_ONCE)
        Notify_Show(0, Str_Load(IDS_APPTITLE), Str_Load(IDS_CRASHED), NIIF_WARNING);
}
