/*
 * ABOUTDLG.C
 *   About PMShell. Ctrl+C copies the text, as in the messages of Windows.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include <psapi.h>
#include "aboutdlg.h"
#include "util.h"
#include "version.h"
#include "whichwindows.h"

#define ABOUT_CCH   1200
#define CX_SHARP    64      /* the largest picture that every Windows can read */

/* The processor PMShell was built for. */
#if defined(_M_ARM64) || defined(__aarch64__)
#define OWN_PROCESSOR   PROCESSOR_ARCHITECTURE_ARM64
#elif defined(_WIN64)
#define OWN_PROCESSOR   PROCESSOR_ARCHITECTURE_AMD64
#else
#define OWN_PROCESSOR   PROCESSOR_ARCHITECTURE_INTEL
#endif

/* ---- The text ---- */

/* PROCESS_MEMORY_COUNTERS_EX2, which the headers of some compilers do not have. */
typedef struct MEMORYUSE {
    PROCESS_MEMORY_COUNTERS counters;
    SIZE_T    cbPrivate;
    SIZE_T    cbOwn;            /* in the memory of the computer now, and shared with nobody */
    ULONGLONG cbShared;
} MEMORYUSE;

typedef BOOL (WINAPI *GETMEMORYPROC)(HANDLE hProcess, void *pv, DWORD cb);

/*
 * As the Task Manager shows it. Windows says so since 10 22H2; before that
 * it is what PMShell has asked for, which is a little more. 0 if it says
 * nothing at all.
 */
static SIZE_T GetMemoryInUse(void)
{
    HMODULE hPsapi = NULL;
    GETMEMORYPROC pfn = (GETMEMORYPROC)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),
        "K32GetProcessMemoryInfo");
    MEMORYUSE use;
    SIZE_T cb = 0;

    /* Before Windows 7 it is in a file of its own. */
    if (pfn == NULL && (hPsapi = Library_LoadSystem(L"psapi.dll")) != NULL)
        pfn = (GETMEMORYPROC)(void *)GetProcAddress(hPsapi, "GetProcessMemoryInfo");

    ZeroMemory(&use, sizeof(use));
    use.counters.cb = sizeof(use);
    if (pfn != NULL && pfn(GetCurrentProcess(), &use, sizeof(use)) && use.cbOwn != 0)
        cb = use.cbOwn;
    else if (pfn != NULL && pfn(GetCurrentProcess(), &use.counters, sizeof(use.counters)))
        cb = use.counters.PagefileUsage;

    if (hPsapi != NULL)
        FreeLibrary(hPsapi);
    return cb;
}

/* "66,466,304", in KB, as Windows NT said it. */
static void GetPhysicalMemory(WCHAR *pszOut, UINT cchOut)
{
    MEMORYSTATUSEX status;
    WCHAR szNumber[32], szDecimal[8] = L".", szThousands[8] = L",";
    NUMBERFMTW format;

    ZeroMemory(&status, sizeof(status));
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    wnsprintfW(szNumber, ARRAYSIZE(szNumber), L"%u", (UINT)min(status.ullTotalPhys / 1024, MAXDWORD));

    GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_STHOUSAND, szThousands, ARRAYSIZE(szThousands));
    ZeroMemory(&format, sizeof(format));
    format.Grouping = 3;
    format.lpDecimalSep = szDecimal;
    format.lpThousandSep = szThousands;
    if (GetNumberFormatW(LOCALE_USER_DEFAULT, 0, szNumber, &format, pszOut, (int)cchOut) == 0)
        Str_Copy(pszOut, cchOut, szNumber);
}

static UINT GetKindOf(WORD wProcessor)
{
    switch (wProcessor)
    {
    case PROCESSOR_ARCHITECTURE_INTEL:
        return IDS_ABOUT_32BIT;
    case PROCESSOR_ARCHITECTURE_ARM64:
        return IDS_ABOUT_ARM;
    }
    return IDS_ABOUT_64BIT;
}

void AboutDlg_GetText(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szLine[256];
    WCHAR szPart[128];
    WCHAR szVersion[32];
    WCHAR szBuild[32];

    wnsprintfW(szLine, ARRAYSIZE(szLine), Str_Load(IDS_ABOUT_VERSION), TEXT(VER_STRING),
        Str_Load(GetKindOf(OWN_PROCESSOR)));
    Str_Copy(pszOut, cchOut, szLine);
    Str_Cat(pszOut, cchOut, Str_Load(IDS_ABOUT));

    WhichWindows_GetName(szPart, ARRAYSIZE(szPart));
    WhichWindows_GetNumbers(szVersion, ARRAYSIZE(szVersion), szBuild, ARRAYSIZE(szBuild));
    wnsprintfW(szLine, ARRAYSIZE(szLine), Str_Load(IDS_ABOUT_WINDOWS), szPart, szVersion, szBuild, Str_Load(GetKindOf(WhichWindows_GetProcessor())));
    Str_Cat(pszOut, cchOut, szLine);

    GetPhysicalMemory(szPart, ARRAYSIZE(szPart));
    wnsprintfW(szLine, ARRAYSIZE(szLine), Str_Load(IDS_ABOUT_PHYSICAL), szPart);
    Str_Cat(pszOut, cchOut, szLine);
    StrFormatByteSizeW((LONGLONG)GetMemoryInUse(), szPart, ARRAYSIZE(szPart));
    wnsprintfW(szLine, ARRAYSIZE(szLine), Str_Load(IDS_ABOUT_MEMORY), szPart);
    Str_Cat(pszOut, cchOut, szLine);

    Str_Cat(pszOut, cchOut, Str_Load(IDS_ABOUT_WEB));
    Str_Cat(pszOut, cchOut, TEXT(VER_COPYRIGHT));
    Str_Cat(pszOut, cchOut, Str_Load(IDS_ABOUT_LICENSE));
}

/* ---- The picture ---- */

typedef HRESULT (WINAPI *SCALEDOWNPROC)(HINSTANCE hInst, const WCHAR *pszName, int cx, int cy, HICON *phIcon);

/* Made out of the largest one that is in the file; a smaller one would be blown up. */
static HICON LoadPicture(int cx)
{
    SCALEDOWNPROC pfn = (SCALEDOWNPROC)(void *)GetProcAddress(GetModuleHandleW(L"comctl32.dll"),
        "LoadIconWithScaleDown");
    HICON hIcon = NULL;

    if (pfn != NULL && SUCCEEDED(pfn(g_hInst, MAKEINTRESOURCEW(IDI_APP), cx, cx, &hIcon)))
        return hIcon;

    /* Windows XP cannot read that one. */
    cx = min(cx, CX_SHARP);
    return LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, cx, cx, 0);
}

/* ---- The dialog ---- */

static void CopyText(HWND hwndDlg)
{
    HWND hwndText = GetDlgItem(hwndDlg, IDC_ABOUTTEXT);
    WCHAR *pszText = Mem_Alloc(ABOUT_CCH * sizeof(WCHAR));
    HGLOBAL hText = GlobalAlloc(GMEM_MOVEABLE, 2 * ABOUT_CCH * sizeof(WCHAR));
    WCHAR *psz = hText != NULL && pszText != NULL ? GlobalLock(hText) : NULL;
    UINT i;

    if (psz != NULL)
    {
        /* In what is copied, a line ends with two characters. */
        GetWindowTextW(hwndText, pszText, ABOUT_CCH);
        for (i = 0; pszText[i] != L'\0'; i++)
        {
            if (pszText[i] == L'\n')
                *psz++ = L'\r';
            *psz++ = pszText[i];
        }
        *psz = L'\0';
        GlobalUnlock(hText);
        if (OpenClipboard(hwndDlg))
        {
            EmptyClipboard();
            if (SetClipboardData(CF_UNICODETEXT, hText) != NULL)
                hText = NULL;       /* it is Windows' now */
            CloseClipboard();
        }
    }
    if (hText != NULL)
        GlobalFree(hText);
    Mem_Free(pszText);
}

static WNDPROC s_pfnButton;

/* OK has the keyboard, and nothing else can have it. */
static LRESULT CALLBACK ButtonProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    MSG msg;

    if (uMsg == WM_KEYDOWN && wParam == 'C' && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0)
    {
        /* Its letter would be looked for among the buttons, and not found, with a sound. */
        PeekMessageW(&msg, hwnd, WM_CHAR, WM_CHAR, PM_REMOVE);
        CopyText(GetParent(hwnd));
        return 0;
    }
    return CallWindowProcW(s_pfnButton, hwnd, uMsg, wParam, lParam);
}

static INT_PTR CALLBACK AboutDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    static HICON s_hPicture;
    HWND hwndPicture = GetDlgItem(hwndDlg, IDC_ABOUTPICTURE);
    RECT rc;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        if (GetWindowLongPtrW(hwndDlg, DWLP_USER) != 0)
            return TRUE;        /* not from Windows */
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        GetClientRect(hwndPicture, &rc);
        s_hPicture = LoadPicture(min(rc.right, rc.bottom));
        SendMessageW(hwndPicture, STM_SETICON, (WPARAM)s_hPicture, 0);
        SetDlgItemTextW(hwndDlg, IDC_ABOUTTEXT, (const WCHAR *)lParam);
        s_pfnButton = (WNDPROC)SetWindowLongPtrW(GetDlgItem(hwndDlg, IDCANCEL), GWLP_WNDPROC, (LONG_PTR)ButtonProc);
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDCANCEL || LOWORD(wParam) == IDOK)
        {
            EndDialog(hwndDlg, IDOK);
            return TRUE;
        }
        break;

    case WM_DESTROY:
        SendMessageW(hwndPicture, STM_SETICON, 0, 0);
        if (s_hPicture != NULL)
            DestroyIcon(s_hPicture);
        s_hPicture = NULL;
        break;
    }
    return FALSE;
}

void AboutDlg_Show(HWND hwndOwner)
{
    WCHAR *pszText = Mem_Alloc(ABOUT_CCH * sizeof(WCHAR));

    if (pszText == NULL)
        return;
    AboutDlg_GetText(pszText, ABOUT_CCH);
    DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_ABOUT), hwndOwner, AboutDlgProc, (LPARAM)pszText);
    Mem_Free(pszText);
}
