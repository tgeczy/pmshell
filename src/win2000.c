/*
 * WIN2000.C
 *   Lets PMShell and File Manager start on Windows 2000.
 *
 *   Some functions of Windows XP are not there, and Windows does not start
 *   a program that asks for one it does not have. Most of those of the
 *   shell are there all the same, but with a number instead of a name.
 *
 *   A program calls Windows through pointers, each with the name of its
 *   function and "__imp_" before it. The pointers for these few are here,
 *   so the linker does not ask Windows for them. Each leads to a function
 *   that takes the one of Windows if it has a name, then the one with the
 *   number, and does the work itself if there is neither.
 *
 *   Only the 32-bit version needs this, and that is built with GCC.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#if defined(__MINGW32__) && !defined(_WIN64)

#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <oleacc.h>
#include "names2000.h"

/* The pointer that the linker looks for; cb is the size of all arguments. */
#define TAKES_PLACE_OF(name, cb) \
    void *g_pfn##name __asm__("__imp__" #name "@" #cb) __attribute__((used)) = (void *)My##name

#define NO_NUMBER   0

static void *Find(const WCHAR *pszDll, const char *pszName, WORD wNumber)
{
    HMODULE hDll = GetModuleHandleW(pszDll);
    void *pfn = hDll ? (void *)GetProcAddress(hDll, pszName) : NULL;

    if (pfn == NULL && hDll && wNumber != NO_NUMBER)
        pfn = (void *)GetProcAddress(hDll, MAKEINTRESOURCEA(wNumber));
    return pfn;
}

/* ---- The shell ---- */

static LPITEMIDLIST WINAPI MyILClone(LPCITEMIDLIST pidl)
{
    LPITEMIDLIST (WINAPI *pfn)(LPCITEMIDLIST) = Find(L"shell32.dll", "ILClone", 18);

    return pfn ? pfn(pidl) : NULL;
}

static LPITEMIDLIST WINAPI MyILCombine(LPCITEMIDLIST pidlFirst, LPCITEMIDLIST pidlSecond)
{
    LPITEMIDLIST (WINAPI *pfn)(LPCITEMIDLIST, LPCITEMIDLIST) = Find(L"shell32.dll", "ILCombine", 25);

    return pfn ? pfn(pidlFirst, pidlSecond) : NULL;
}

static LPITEMIDLIST WINAPI MyILFindLastID(LPCITEMIDLIST pidl)
{
    LPITEMIDLIST (WINAPI *pfn)(LPCITEMIDLIST) = Find(L"shell32.dll", "ILFindLastID", 16);

    return pfn ? pfn(pidl) : NULL;
}

static UINT WINAPI MyILGetSize(LPCITEMIDLIST pidl)
{
    UINT (WINAPI *pfn)(LPCITEMIDLIST) = Find(L"shell32.dll", "ILGetSize", 152);

    return pfn ? pfn(pidl) : 0;
}

static void WINAPI MyILFree(LPITEMIDLIST pidl)
{
    void (WINAPI *pfn)(LPITEMIDLIST) = Find(L"shell32.dll", "ILFree", 155);

    if (pfn)
        pfn(pidl);
}

static BOOL WINAPI MySHObjectProperties(HWND hwnd, DWORD dwType, LPCWSTR pszObject, LPCWSTR pszPage)
{
    BOOL (WINAPI *pfn)(HWND, DWORD, LPCWSTR, LPCWSTR) = Find(L"shell32.dll", "SHObjectProperties", 178);

    return pfn ? pfn(hwnd, dwType, pszObject, pszPage) : FALSE;
}

static BOOL WINAPI MyIsLFNDriveW(LPCWSTR pszPath)
{
    BOOL (WINAPI *pfn)(LPCWSTR) = Find(L"shell32.dll", "IsLFNDriveW", 42);

    return pfn ? pfn(pszPath) : TRUE;
}

static int WINAPI MyIsNetDrive(int iDrive)
{
    int (WINAPI *pfn)(int) = Find(L"shell32.dll", "IsNetDrive", 66);

    return pfn ? pfn(iDrive) : 0;
}

static BOOL WINAPI MyIsUserAnAdmin(void)
{
    BOOL (WINAPI *pfn)(void) = Find(L"shell32.dll", "IsUserAnAdmin", 680);

    return pfn ? pfn() : FALSE;
}

/* The desktop is the folder that all others are in, and can read every name. */
static HRESULT WINAPI MySHParseDisplayName(LPCWSTR pszName, IBindCtx *pbc, LPITEMIDLIST *ppidl,
    SFGAOF dwAsked, SFGAOF *pdwAttrs)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, IBindCtx *, LPITEMIDLIST *, SFGAOF, SFGAOF *) =
        Find(L"shell32.dll", "SHParseDisplayName", NO_NUMBER);
    IShellFolder *pDesktop;
    ULONG dwAttrs = dwAsked;
    HRESULT hr;

    if (pfn)
        return pfn(pszName, pbc, ppidl, dwAsked, pdwAttrs);

    *ppidl = NULL;
    hr = SHGetDesktopFolder(&pDesktop);
    if (FAILED(hr))
        return hr;

    hr = IShellFolder_ParseDisplayName(pDesktop, NULL, pbc, (LPWSTR)pszName, NULL, ppidl, dwAsked ? &dwAttrs : NULL);
    IShellFolder_Release(pDesktop);
    if (pdwAttrs)
        *pdwAttrs = SUCCEEDED(hr) ? dwAttrs & dwAsked : 0;
    return hr;
}

TAKES_PLACE_OF(ILClone, 4);
TAKES_PLACE_OF(ILCombine, 8);
TAKES_PLACE_OF(ILFindLastID, 4);
TAKES_PLACE_OF(ILGetSize, 4);
TAKES_PLACE_OF(ILFree, 4);
TAKES_PLACE_OF(SHObjectProperties, 16);
TAKES_PLACE_OF(IsLFNDriveW, 4);
TAKES_PLACE_OF(IsNetDrive, 4);
TAKES_PLACE_OF(IsUserAnAdmin, 0);
TAKES_PLACE_OF(SHParseDisplayName, 20);

/* ---- The system ---- */

/* Windows 2000 with 32 bits runs on nothing else. */
static void WINAPI MyGetNativeSystemInfo(SYSTEM_INFO *psi)
{
    void (WINAPI *pfn)(SYSTEM_INFO *) = Find(L"kernel32.dll", "GetNativeSystemInfo", NO_NUMBER);

    if (pfn)
        pfn(psi);
    else
        GetSystemInfo(psi);
}

/* Here only which module an address is in; nobody asks for more. */
static BOOL WINAPI MyGetModuleHandleExW(DWORD dwFlags, LPCWSTR pszModule, HMODULE *phModule)
{
    BOOL (WINAPI *pfn)(DWORD, LPCWSTR, HMODULE *) = Find(L"kernel32.dll", "GetModuleHandleExW", NO_NUMBER);
    MEMORY_BASIC_INFORMATION mbi;

    if (pfn)
        return pfn(dwFlags, pszModule, phModule);

    *phModule = NULL;
    if ((dwFlags & GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS) && VirtualQuery(pszModule, &mbi, sizeof(mbi)) != 0 &&
        mbi.Type == MEM_IMAGE)
        *phModule = (HMODULE)mbi.AllocationBase;
    return *phModule != NULL;
}

/* Before Windows Vista the words of a program follow the language of the thread. */
static LANGID WINAPI MySetThreadUILanguage(LANGID wLanguage)
{
    LANGID (WINAPI *pfn)(LANGID) = Find(L"kernel32.dll", "SetThreadUILanguage", NO_NUMBER);

    if (pfn)
        return pfn(wLanguage);
    return SetThreadLocale(MAKELCID(wLanguage, SORT_DEFAULT)) ? wLanguage : 0;
}

TAKES_PLACE_OF(GetNativeSystemInfo, 4);
TAKES_PLACE_OF(GetModuleHandleExW, 12);
TAKES_PLACE_OF(SetThreadUILanguage, 4);

/* ---- The registry ---- */

/*
 * Which half of the registry of a 64-bit Windows is meant. Windows 2000
 * has only one, and refuses a key that is asked for in this way.
 */
static REGSAM KnownRights(REGSAM samWanted)
{
    return LOWORD(GetVersion()) == MAKEWORD(5, 0) ? samWanted & ~(REGSAM)(KEY_WOW64_64KEY | KEY_WOW64_32KEY) : samWanted;
}

static LONG WINAPI MyRegOpenKeyExW(HKEY hkey, LPCWSTR pszKey, DWORD dwOptions, REGSAM samWanted, HKEY *phkey)
{
    LONG (WINAPI *pfn)(HKEY, LPCWSTR, DWORD, REGSAM, HKEY *) = Find(L"advapi32.dll", "RegOpenKeyExW", NO_NUMBER);

    return pfn ? pfn(hkey, pszKey, dwOptions, KnownRights(samWanted), phkey) : ERROR_PROC_NOT_FOUND;
}

static LONG WINAPI MyRegCreateKeyExW(HKEY hkey, LPCWSTR pszKey, DWORD dwReserved, LPWSTR pszClass, DWORD dwOptions,
    REGSAM samWanted, LPSECURITY_ATTRIBUTES psa, HKEY *phkey, DWORD *pdwDone)
{
    LONG (WINAPI *pfn)(HKEY, LPCWSTR, DWORD, LPWSTR, DWORD, REGSAM, LPSECURITY_ATTRIBUTES, HKEY *, DWORD *) =
        Find(L"advapi32.dll", "RegCreateKeyExW", NO_NUMBER);

    return pfn ? pfn(hkey, pszKey, dwReserved, pszClass, dwOptions, KnownRights(samWanted), psa, phkey, pdwDone) :
        ERROR_PROC_NOT_FOUND;
}

TAKES_PLACE_OF(RegOpenKeyExW, 20);
TAKES_PLACE_OF(RegCreateKeyExW, 36);

/* ---- The names for screen readers ---- */

static HRESULT WINAPI MyCoCreateInstance(REFCLSID rclsid, IUnknown *pOuter, DWORD dwContext, REFIID riid, void **ppv)
{
    HRESULT (WINAPI *pfn)(REFCLSID, IUnknown *, DWORD, REFIID, void **) =
        Find(L"ole32.dll", "CoCreateInstance", NO_NUMBER);
    HRESULT hr = pfn ? pfn(rclsid, pOuter, dwContext, riid, ppv) : E_FAIL;

    if (hr == REGDB_E_CLASSNOTREG && IsEqualCLSID(rclsid, &CLSID_AccPropServices))
        hr = Names2000_Get(ppv);
    return hr;
}

TAKES_PLACE_OF(CoCreateInstance, 20);

#else

/* A file with nothing in it is not C. */
typedef int WIN2000_NOT_NEEDED;

#endif
