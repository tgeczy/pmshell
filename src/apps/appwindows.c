/*
 * APPWINDOWS.C
 *   Which program an open window is of.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "appwindows.h"
#include "apps.h"
#include "desks.h"
#include "sysint.h"
#include "tasks.h"
#include "util.h"

#define WINDOWS_MAX     1024
#define PRODUCT_CCH     40          /* what the Windows Installer calls its things, all as long as this */
#define FEATURE_CCH     40

/* Newer than Windows XP. */
#define QUERY_LIMITED   0x1000

typedef BOOL (WINAPI *PFNIMAGENAME)(HANDLE hProcess, DWORD dwFlags, WCHAR *pszOut, DWORD *pcch);
typedef DWORD (WINAPI *PFNMODULENAME)(HANDLE hProcess, HMODULE hModule, WCHAR *pszOut, DWORD cch);
typedef LONG (WINAPI *PFNAPPNAME)(HANDLE hProcess, UINT32 *pcch, WCHAR *pszOut);
typedef HRESULT (WINAPI *PFNWINDOWSTORE)(HWND hwnd, REFIID riid, void **ppv);
typedef UINT (WINAPI *PFNGETTARGET)(const WCHAR *pszFile, WCHAR *pszProduct, WCHAR *pszFeature, WCHAR *pszComponent);
typedef int (WINAPI *PFNGETCOMPONENT)(const WCHAR *pszProduct, const WCHAR *pszComponent, WCHAR *pszOut, DWORD *pcch);

/* System.AppUserModel.ID */
static const PROPERTYKEY c_keyName =
    { { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 5 };

/* ---- What they are ---- */

static void ReadName(IPropertyStore *pStore, APPID *pai)
{
    PROPVARIANT pv;

    ZeroMemory(&pv, sizeof(pv));
    if (FAILED(IPropertyStore_GetValue(pStore, &c_keyName, &pv)))
        return;

    if (pv.vt == VT_LPWSTR && pv.pwszVal != NULL)
        Str_Copy(pai->szName, ARRAYSIZE(pai->szName), pv.pwszVal);
    else if (pv.vt == VT_BSTR && pv.bstrVal != NULL)
        Str_Copy(pai->szName, ARRAYSIZE(pai->szName), pv.bstrVal);
    PropVariantClear(&pv);
}

/* The Windows Installer writes shortcuts that do not say which file they start; it has to be asked. */
static void AskInstaller(const WCHAR *pszPath, APPID *pai)
{
    HMODULE hMsi = LoadLibraryW(L"msi.dll");
    PFNGETTARGET pfnTarget = (PFNGETTARGET)(void *)GetProcAddress(hMsi, "MsiGetShortcutTargetW");
    PFNGETCOMPONENT pfnComponent = (PFNGETCOMPONENT)(void *)GetProcAddress(hMsi, "MsiGetComponentPathW");
    WCHAR szProduct[PRODUCT_CCH], szFeature[FEATURE_CCH], szComponent[PRODUCT_CCH];
    WCHAR szFile[MAX_PATH] = L"";
    DWORD cch = ARRAYSIZE(szFile);

    if (pfnTarget != NULL && pfnComponent != NULL &&
        pfnTarget(pszPath, szProduct, szFeature, szComponent) == ERROR_SUCCESS)
    {
        pfnComponent(szProduct, szComponent, szFile, &cch);

        /* "02:\..." is a place in the registry. */
        if (szFile[0] != L'\0' && !(szFile[0] >= L'0' && szFile[0] <= L'9'))
            Str_Copy(pai->szProgram, ARRAYSIZE(pai->szProgram), szFile);
    }

    if (hMsi != NULL)
        FreeLibrary(hMsi);
}

/*
 * A 32-bit program on a 64-bit Windows is told "Program Files (x86)" also of
 * a program that is in "Program Files".
 */
static void CorrectFolder(WCHAR *pszProgram)
{
    static const WCHAR c_szMark[] = L" (x86)";
    WCHAR szOther[MAX_PATH];
    WCHAR *pszMark;

    Str_Copy(szOther, ARRAYSIZE(szOther), pszProgram);
    pszMark = StrStrIW(szOther, c_szMark);
    if (pszMark == NULL || PathFileExistsW(pszProgram))
        return;

    Str_Copy(pszMark, ARRAYSIZE(szOther) - (UINT)(pszMark - szOther),
        pszProgram + (pszMark - szOther) + ARRAYSIZE(c_szMark) - 1);
    if (PathFileExistsW(szOther))
        Str_Copy(pszProgram, MAX_PATH, szOther);
}

static void ReadShortcut(const WCHAR *pszPath, APPID *pai)
{
    IShellLinkW *pLink;
    IPersistFile *pFile;
    IPropertyStore *pStore;

    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&pLink)))
        return;

    if (SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
    {
        /* Not Resolve: that looks for a program that is gone, and may ask. */
        if (SUCCEEDED(IPersistFile_Load(pFile, pszPath, STGM_READ)))
        {
            IShellLinkW_GetPath(pLink, pai->szProgram, ARRAYSIZE(pai->szProgram), NULL, 0);
            CorrectFolder(pai->szProgram);
            IShellLinkW_GetArguments(pLink, pai->szArguments, ARRAYSIZE(pai->szArguments));
            if (SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPropertyStore, (void **)&pStore)))
            {
                ReadName(pStore, pai);
                IPropertyStore_Release(pStore);
            }
            AskInstaller(pszPath, pai);
        }
        IPersistFile_Release(pFile);
    }
    IShellLinkW_Release(pLink);
}

void AppWindows_GetOfItem(const WCHAR *pszPath, APPID *pai)
{
    const WCHAR *pszName = StrRChrW(pszPath, NULL, L'\\');

    ZeroMemory(pai, sizeof(*pai));
    if (Apps_IsApp(pszPath))
        Str_Copy(pai->szName, ARRAYSIZE(pai->szName), pszName != NULL ? pszName + 1 : pszPath);
    else if (lstrcmpiW(PathFindExtensionW(pszPath), L".lnk") == 0)
        ReadShortcut(pszPath, pai);
    else
        Str_Copy(pai->szProgram, ARRAYSIZE(pai->szProgram), pszPath);
}

static void ReadWindowName(HWND hwnd, APPID *pai)
{
    PFNWINDOWSTORE pfnStore = (PFNWINDOWSTORE)(void *)GetProcAddress(GetModuleHandleW(L"shell32.dll"),
        "SHGetPropertyStoreForWindow");
    IPropertyStore *pStore;

    if (pfnStore == NULL || FAILED(pfnStore(hwnd, &IID_IPropertyStore, (void **)&pStore)))
        return;
    ReadName(pStore, pai);
    IPropertyStore_Release(pStore);
}

/* This much a program may ask of one with more rights than its own, from Windows Vista on. */
static void ReadProcess(DWORD idProcess, APPID *pai)
{
    HMODULE hKernel = GetModuleHandleW(L"kernel32.dll");
    PFNIMAGENAME pfnImage = (PFNIMAGENAME)(void *)GetProcAddress(hKernel, "QueryFullProcessImageNameW");
    PFNAPPNAME pfnApp = (PFNAPPNAME)(void *)GetProcAddress(hKernel, "GetApplicationUserModelId");
    HANDLE hProcess = OpenProcess(pfnImage != NULL ? QUERY_LIMITED : PROCESS_QUERY_INFORMATION | PROCESS_VM_READ,
        FALSE, idProcess);
    DWORD cch = ARRAYSIZE(pai->szProgram);
    UINT32 cchName = ARRAYSIZE(pai->szName);
    PFNMODULENAME pfnModule;
    HMODULE hPsapi;

    if (hProcess == NULL)
        return;

    if (pfnImage != NULL)
    {
        if (!pfnImage(hProcess, 0, pai->szProgram, &cch))
            pai->szProgram[0] = L'\0';
    }
    else if ((hPsapi = LoadLibraryW(L"psapi.dll")) != NULL)
    {
        pfnModule = (PFNMODULENAME)(void *)GetProcAddress(hPsapi, "GetModuleFileNameExW");
        if (pfnModule == NULL || pfnModule(hProcess, NULL, pai->szProgram, cch) == 0)
            pai->szProgram[0] = L'\0';
        FreeLibrary(hPsapi);
    }

    if (pai->szName[0] == L'\0' && pfnApp != NULL && pfnApp(hProcess, &cchName, pai->szName) != ERROR_SUCCESS)
        pai->szName[0] = L'\0';
    CloseHandle(hProcess);
}

void AppWindows_GetOfWindow(HWND hwnd, APPID *pai)
{
    DWORD idProcess = 0;

    ZeroMemory(pai, sizeof(*pai));
    ReadWindowName(hwnd, pai);
    GetWindowThreadProcessId(hwnd, &idProcess);
    ReadProcess(idProcess, pai);
}

BOOL AppWindows_IsSame(const APPID *paiItem, const APPID *paiWindow)
{
    const WCHAR *pszFile = PathFindFileNameW(paiWindow->szProgram);

    /* A page that a browser has made a program of has the browser's file, and a name of its own. */
    if (paiItem->szName[0] != L'\0' && paiWindow->szName[0] != L'\0')
        return lstrcmpiW(paiItem->szName, paiWindow->szName) == 0;

    if (paiItem->szProgram[0] == L'\0' || pszFile[0] == L'\0')
        return FALSE;

    return lstrcmpiW(paiItem->szProgram, paiWindow->szProgram) == 0 ||
        StrStrIW(paiItem->szArguments, pszFile) != NULL;
}

/* Too much for the stack. */
typedef struct LOOKING {
    APPID item;
    APPID window;
    HWND  ahwnd[WINDOWS_MAX];
} LOOKING;

UINT AppWindows_List(const WCHAR *pszPath, HWND *phwnd, UINT cMax)
{
    LOOKING *pl = (LOOKING *)Mem_Alloc(sizeof(*pl));
    UINT cAll, c = 0;
    UINT i;

    if (pl == NULL)
        return 0;

    AppWindows_GetOfItem(pszPath, &pl->item);
    cAll = Tasks_List(pl->ahwnd, WINDOWS_MAX);
    cAll += Desks_ListAway(pl->ahwnd + cAll, WINDOWS_MAX - cAll);
    for (i = 0; i < cAll && c < cMax; i++)
    {
        g_sysint.GetAppOfWindow(pl->ahwnd[i], &pl->window);
        if (AppWindows_IsSame(&pl->item, &pl->window))
            phwnd[c++] = pl->ahwnd[i];
    }

    Mem_Free(pl);
    return c;
}
