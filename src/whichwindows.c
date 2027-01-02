/*
 * WHICHWINDOWS.C
 *   Which Windows this is.
 *
 *   Windows itself puts its name together in winbrand.dll, from Windows 7
 *   on. Older ones are known by their numbers. The name in the registry is
 *   not used: on Windows 11 it still says 10. Only the number of the last
 *   update is nowhere else.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "whichwindows.h"
#include "util.h"

#define BUILD_WINDOWS11     22000

/* Microsoft's compiler would have nobody call GetVersion, which is right for the oldest Windows. */
#ifdef _MSC_VER
#pragma warning(disable: 4996)
#endif

typedef LONG (WINAPI *RTLGETVERSIONPROC)(OSVERSIONINFOEXW *posvi);
typedef WCHAR *(WINAPI *BRANDINGPROC)(const WCHAR *pszFormat);
typedef BOOL (WINAPI *ISWOW64PROCESS2PROC)(HANDLE hProcess, USHORT *pwProcess, USHORT *pwComputer);

/* By the major and minor number. */
static const struct {
    WORD wVersion;
    UINT idsName;
} c_aNames[] = {
    { 0x0500, IDS_WINDOWS_2000 },
    { 0x0501, IDS_WINDOWS_XP },
    { 0x0600, IDS_WINDOWS_VISTA },
    { 0x0601, IDS_WINDOWS_7 },
    { 0x0602, IDS_WINDOWS_8 },
    { 0x0603, IDS_WINDOWS_81 },
    { 0x0A00, IDS_WINDOWS_10 }
};

void WhichWindows_GetVersion(OSVERSIONINFOEXW *posvi)
{
    RTLGETVERSIONPROC pfn = (RTLGETVERSIONPROC)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    DWORD dwVersion;

    ZeroMemory(posvi, sizeof(*posvi));
    posvi->dwOSVersionInfoSize = sizeof(*posvi);
    if (pfn != NULL && pfn(posvi) == 0)
        return;

    /* Where that is missing, Windows is too old to say anything but the truth here. */
    dwVersion = GetVersion();
    posvi->dwMajorVersion = LOBYTE(LOWORD(dwVersion));
    posvi->dwMinorVersion = HIBYTE(LOWORD(dwVersion));
    posvi->dwBuildNumber = HIWORD(dwVersion);
    posvi->wProductType = VER_NT_WORKSTATION;
}

void WhichWindows_GetNumbers(WCHAR *pszVersion, UINT cchVersion, WCHAR *pszBuild, UINT cchBuild)
{
    OSVERSIONINFOEXW osvi;
    WCHAR szName[32];
    DWORD dwUpdate = 0, dwType, cb = sizeof(dwUpdate);
    HKEY hKey;

    WhichWindows_GetVersion(&osvi);
    wnsprintfW(pszVersion, (int)cchVersion, L"%u.%u", osvi.dwMajorVersion, osvi.dwMinorVersion);
    wnsprintfW(pszBuild, (int)cchBuild, L"%u", osvi.dwBuildNumber);

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", 0,
        KEY_READ | KEY_WOW64_64KEY, &hKey) != ERROR_SUCCESS)
        return;
    if (RegQueryValueExW(hKey, L"UBR", NULL, &dwType, (BYTE *)&dwUpdate, &cb) == ERROR_SUCCESS && dwType == REG_DWORD)
        wnsprintfW(pszBuild, (int)cchBuild, L"%u.%u", osvi.dwBuildNumber, dwUpdate);

    /* A text from there need not have a zero at its end. */
    ZeroMemory(szName, sizeof(szName));
    cb = sizeof(szName) - sizeof(WCHAR);
    if (RegQueryValueExW(hKey, L"DisplayVersion", NULL, &dwType, (BYTE *)szName, &cb) == ERROR_SUCCESS &&
        dwType == REG_SZ && szName[0] != L'\0')
        Str_Copy(pszVersion, cchVersion, szName);
    RegCloseKey(hKey);
}

/* FALSE if it does not say. */
static BOOL AskForName(WCHAR *pszOut, UINT cchOut)
{
    HMODULE hmod = Library_LoadSystem(L"winbrand.dll");
    BRANDINGPROC pfn = hmod != NULL ? (BRANDINGPROC)(void *)GetProcAddress(hmod, "BrandingFormatString") : NULL;
    WCHAR *psz = pfn != NULL ? pfn(L"%WINDOWS_LONG%") : NULL;

    /* What it does not know it gives back as it is. */
    pszOut[0] = L'\0';
    if (psz != NULL && psz[0] != L'%')
        Str_Copy(pszOut, cchOut, psz);
    if (psz != NULL)
        GlobalFree(psz);
    if (hmod != NULL)
        FreeLibrary(hmod);
    return pszOut[0] != L'\0';
}

static UINT FindName(const OSVERSIONINFOEXW *posvi)
{
    WORD wVersion = MAKEWORD(posvi->dwMinorVersion, posvi->dwMajorVersion);
    UINT i;

    /* A server has the numbers of a Windows with quite another name. */
    if (posvi->wProductType != VER_NT_WORKSTATION)
        return IDS_WINDOWS_SERVER;
    if (wVersion == 0x0A00 && posvi->dwBuildNumber >= BUILD_WINDOWS11)
        return IDS_WINDOWS_11;
    if (wVersion == 0x0502)
        return IDS_WINDOWS_XP;      /* the one with 64 bits */

    for (i = 0; i < ARRAYSIZE(c_aNames); i++)
    {
        if (c_aNames[i].wVersion == wVersion)
            return c_aNames[i].idsName;
    }
    return IDS_WINDOWS_ANY;
}

void WhichWindows_GetName(WCHAR *pszOut, UINT cchOut)
{
    OSVERSIONINFOEXW osvi;

    WhichWindows_GetVersion(&osvi);
    if (!AskForName(pszOut, cchOut))
        Str_Copy(pszOut, cchOut, Str_Load(FindName(&osvi)));

    if (osvi.szCSDVersion[0] != L'\0')
    {
        Str_Cat(pszOut, cchOut, L", ");
        Str_Cat(pszOut, cchOut, osvi.szCSDVersion);
    }
}

WORD WhichWindows_GetProcessor(void)
{
    ISWOW64PROCESS2PROC pfn = (ISWOW64PROCESS2PROC)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),
        "IsWow64Process2");
    USHORT wProcess = 0, wComputer = 0;
    SYSTEM_INFO si;

    /* Windows on ARM tells a program for another processor that it runs on that one. Only this says otherwise. */
    if (pfn != NULL && pfn(GetCurrentProcess(), &wProcess, &wComputer) && wComputer == IMAGE_FILE_MACHINE_ARM64)
        return PROCESSOR_ARCHITECTURE_ARM64;

    GetNativeSystemInfo(&si);
    return si.wProcessorArchitecture;
}
