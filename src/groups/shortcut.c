/*
 * SHORTCUT.C
 *   Reading and writing shortcut files.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "shortcut.h"
#include "util.h"

#define PROGRAM_CCH     1024

BOOL Shortcut_Create(const WCHAR *pszLinkFile, const WCHAR *pszCommand)
{
    static WCHAR s_szProgram[PROGRAM_CCH];
    WCHAR szFull[MAX_PATH];
    WCHAR szFolder[MAX_PATH];
    const WCHAR *pszArgs = Path_SplitCommand(pszCommand, s_szProgram, ARRAYSIZE(s_szProgram));
    IShellLinkW *pLink = NULL;
    IPersistFile *pFile = NULL;
    BOOL fDone = FALSE;

    /* A bare name such as "notepad.exe" is looked up as the Run box would. */
    if (PathIsFileSpecW(s_szProgram) &&
        SearchPathW(NULL, s_szProgram, L".exe", ARRAYSIZE(szFull), szFull, NULL))
        Str_Copy(s_szProgram, ARRAYSIZE(s_szProgram), szFull);

    /* The program starts in its own folder. */
    Str_Copy(szFolder, ARRAYSIZE(szFolder), s_szProgram);
    if (!PathRemoveFileSpecW(szFolder))
        szFolder[0] = L'\0';

    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
        &IID_IShellLinkW, (void **)&pLink)))
        return FALSE;

    IShellLinkW_SetPath(pLink, s_szProgram);
    IShellLinkW_SetArguments(pLink, pszArgs);
    if (szFolder[0] != L'\0')
        IShellLinkW_SetWorkingDirectory(pLink, szFolder);

    if (SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
    {
        fDone = SUCCEEDED(IPersistFile_Save(pFile, pszLinkFile, TRUE));
        IPersistFile_Release(pFile);
    }

    IShellLinkW_Release(pLink);
    return fDone;
}

/* ---- What it starts ---- */

/* FALSE too for what is no program or file, such as an app of the Store. */
static BOOL ReadProgram(const WCHAR *pszLinkFile, WCHAR *pszOut, int cchOut, WIN32_FIND_DATAW *pfd)
{
    IShellLinkW *pLink;
    IPersistFile *pFile;

    pszOut[0] = L'\0';
    ZeroMemory(pfd, sizeof(*pfd));
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&pLink)))
        return FALSE;

    if (SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
    {
        /* Not Resolve: that looks for a program that is gone, and may ask. */
        if (SUCCEEDED(IPersistFile_Load(pFile, pszLinkFile, STGM_READ)))
            IShellLinkW_GetPath(pLink, pszOut, cchOut, pfd, 0);
        IPersistFile_Release(pFile);
    }

    IShellLinkW_Release(pLink);
    return pszOut[0] != L'\0';
}

BOOL Shortcut_IsSameProgram(const WCHAR *pszLinkFile, const WCHAR *pszOther)
{
    WCHAR szFirst[MAX_PATH], szSecond[MAX_PATH];
    WIN32_FIND_DATAW fd;

    return ReadProgram(pszLinkFile, szFirst, ARRAYSIZE(szFirst), &fd) &&
        ReadProgram(pszOther, szSecond, ARRAYSIZE(szSecond), &fd) && lstrcmpiW(szFirst, szSecond) == 0;
}

BOOL Shortcut_GetFolder(const WCHAR *pszLinkFile, WCHAR *pszOut, int cchOut)
{
    WIN32_FIND_DATAW fd;

    if (lstrcmpiW(PathFindExtensionW(pszLinkFile), L".lnk") != 0 || !ReadProgram(pszLinkFile, pszOut, cchOut, &fd))
        return FALSE;

    /* The shortcut knows what it was made for: no disk is asked about a program. */
    if (fd.dwFileAttributes != 0 && !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        return FALSE;
    return PathIsDirectoryW(pszOut) != 0;
}

/* ---- What the file itself says; Microsoft has published how, as MS-SHLLINK ---- */

#define HEADER_CB       76
#define AT_FLAGS        20
#define AT_KEY          64
#define FLAG2_ADMIN     0x20    /* in the second byte of the flags */

static BOOL ReadHeader(const WCHAR *pszLinkFile, BYTE *ab)
{
    DWORD cb = 0;
    HANDLE hFile = CreateFileW(pszLinkFile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, 0, NULL);

    if (hFile == INVALID_HANDLE_VALUE)
        return FALSE;

    if (!ReadFile(hFile, ab, HEADER_CB, &cb, NULL))
        cb = 0;
    CloseHandle(hFile);

    return cb == HEADER_CB && ab[0] == HEADER_CB;
}

BOOL Shortcut_IsForAdmin(const WCHAR *pszLinkFile)
{
    BYTE ab[HEADER_CB];

    return ReadHeader(pszLinkFile, ab) && (ab[AT_FLAGS + 1] & FLAG2_ADMIN) != 0;
}

/* The key, and in the high byte what is held with it, HOTKEYF_*. */
static WORD ReadKey(const WCHAR *pszLinkFile)
{
    const WCHAR *pszExtension = PathFindExtensionW(pszLinkFile);
    BYTE ab[HEADER_CB];

    if (lstrcmpiW(pszExtension, L".url") == 0)
        return (WORD)GetPrivateProfileIntW(L"InternetShortcut", L"HotKey", 0, pszLinkFile);

    if (lstrcmpiW(pszExtension, L".lnk") != 0 || !ReadHeader(pszLinkFile, ab))
        return 0;

    return MAKEWORD(ab[AT_KEY], ab[AT_KEY + 1]);
}

BOOL Shortcut_GetKey(const WCHAR *pszLinkFile, UINT *pfModifiers, UINT *pvkKey)
{
    WORD wKey = ReadKey(pszLinkFile);
    BYTE fHeld = HIBYTE(wKey);

    *pvkKey = LOBYTE(wKey);
    *pfModifiers = (fHeld & HOTKEYF_SHIFT ? MOD_SHIFT : 0u) | (fHeld & HOTKEYF_CONTROL ? MOD_CONTROL : 0u) |
        (fHeld & HOTKEYF_ALT ? MOD_ALT : 0u);

    return *pvkKey != 0 && ((*pfModifiers & (MOD_CONTROL | MOD_ALT)) != 0 || (*pvkKey >= VK_F1 && *pvkKey <= VK_F24));
}
