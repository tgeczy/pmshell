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

const WCHAR *Shortcut_FindProgram(const WCHAR *pszCommand, WCHAR *pszProgram, UINT cchProgram)
{
    WCHAR szFull[MAX_PATH];
    const WCHAR *pszArgs = Path_SplitCommand(pszCommand, pszProgram, cchProgram);

    /* A bare name such as "notepad.exe" is looked up as the Run box would. */
    if (PathIsFileSpecW(pszProgram) && SearchPathW(NULL, pszProgram, L".exe", ARRAYSIZE(szFull), szFull, NULL))
        Str_Copy(pszProgram, cchProgram, szFull);
    return pszArgs;
}

static BOOL IsDriveGone(const WCHAR *pszPath)
{
    WCHAR szRoot[] = L"?:\\";

    if (pszPath[0] == L'\0' || pszPath[1] != L':')
        return FALSE;
    szRoot[0] = pszPath[0];
    return GetDriveTypeW(szRoot) == DRIVE_NO_ROOT_DIR;
}

/*
 * On a drive that is not there Windows XP makes "Z:\\no_such" of
 * "Z:\\no such". The shortcut has a place for the path as it was meant, and
 * Windows goes by that one when it is opened.
 */
static void KeepRealPath(IShellLinkW *pLink, const WCHAR *pszProgram)
{
    WCHAR szNow[MAX_PATH] = L"";
    IShellLinkDataList *pList;
    EXP_SZ_LINK exp;
    DWORD dwFlags = 0;

    if (lstrlenW(pszProgram) >= MAX_PATH || !IsDriveGone(pszProgram))
        return;
    IShellLinkW_GetPath(pLink, szNow, ARRAYSIZE(szNow), NULL, SLGP_RAWPATH);
    if (lstrcmpiW(szNow, pszProgram) == 0 ||
        FAILED(IShellLinkW_QueryInterface(pLink, &IID_IShellLinkDataList, (void **)&pList)))
        return;

    ZeroMemory(&exp, sizeof(exp));
    exp.cbSize = sizeof(exp);
    exp.dwSignature = EXP_SZ_LINK_SIG;
    WideCharToMultiByte(CP_ACP, 0, pszProgram, -1, exp.szTarget, ARRAYSIZE(exp.szTarget) - 1, NULL, NULL);
    Str_Copy(exp.swzTarget, ARRAYSIZE(exp.swzTarget), pszProgram);
    if (SUCCEEDED(IShellLinkDataList_AddDataBlock(pList, &exp)) && SUCCEEDED(IShellLinkDataList_GetFlags(pList, &dwFlags)))
        IShellLinkDataList_SetFlags(pList, dwFlags | SLDF_HAS_EXP_SZ);
    IShellLinkDataList_Release(pList);
}

BOOL Shortcut_CreateFrom(const WCHAR *pszLinkFile, const NEWSHORTCUT *pns)
{
    static WCHAR s_szProgram[PROGRAM_CCH];
    WCHAR szFolder[MAX_PATH];
    const WCHAR *pszArgs = pns->pszArgs;
    IShellLinkW *pLink = NULL;
    IPersistFile *pFile = NULL;
    BOOL fDone = FALSE;

    if (pns->pszProgram != NULL)
        Str_Copy(s_szProgram, ARRAYSIZE(s_szProgram), pns->pszProgram);
    else
        pszArgs = Shortcut_FindProgram(pns->pszCommand, s_szProgram, ARRAYSIZE(s_szProgram));

    /* The program starts in its own folder, unless the user has said where. */
    Str_Copy(szFolder, ARRAYSIZE(szFolder), pns->pszFolder != NULL ? pns->pszFolder : L"");
    if (szFolder[0] == L'\0')
    {
        Str_Copy(szFolder, ARRAYSIZE(szFolder), s_szProgram);
        if (!PathRemoveFileSpecW(szFolder))
            szFolder[0] = L'\0';
    }

    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
        &IID_IShellLinkW, (void **)&pLink)))
        return FALSE;

    IShellLinkW_SetPath(pLink, s_szProgram);
    KeepRealPath(pLink, s_szProgram);
    IShellLinkW_SetArguments(pLink, pszArgs != NULL ? pszArgs : L"");
    if (szFolder[0] != L'\0')
        IShellLinkW_SetWorkingDirectory(pLink, szFolder);
    if (pns->wKey != 0)
        IShellLinkW_SetHotkey(pLink, pns->wKey);
    if (pns->fMinimized)
        IShellLinkW_SetShowCmd(pLink, SW_SHOWMINNOACTIVE);
    if (pns->pszIconFile != NULL && pns->pszIconFile[0] != L'\0')
        IShellLinkW_SetIconLocation(pLink, pns->pszIconFile, pns->iIcon);

    if (SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
    {
        fDone = SUCCEEDED(IPersistFile_Save(pFile, pszLinkFile, TRUE));
        IPersistFile_Release(pFile);
    }

    IShellLinkW_Release(pLink);
    return fDone;
}

BOOL Shortcut_Create(const WCHAR *pszLinkFile, const WCHAR *pszCommand)
{
    NEWSHORTCUT ns;

    ZeroMemory(&ns, sizeof(ns));
    ns.pszCommand = pszCommand;
    return Shortcut_CreateFrom(pszLinkFile, &ns);
}

/* ---- What it starts ---- */

/* FALSE too for what is no program or file, such as an app of the Store. pszArgs may be NULL. */
static BOOL ReadProgram(const WCHAR *pszLinkFile, WCHAR *pszOut, int cchOut, WIN32_FIND_DATAW *pfd,
    WCHAR *pszArgs, int cchArgs)
{
    IShellLinkW *pLink;
    IPersistFile *pFile;

    pszOut[0] = L'\0';
    if (pszArgs != NULL)
        pszArgs[0] = L'\0';
    ZeroMemory(pfd, sizeof(*pfd));
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&pLink)))
        return FALSE;

    if (SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
    {
        /* Not Resolve: that looks for a program that is gone, and may ask. */
        if (SUCCEEDED(IPersistFile_Load(pFile, pszLinkFile, STGM_READ)))
        {
            IShellLinkW_GetPath(pLink, pszOut, cchOut, pfd, 0);
            if (IsDriveGone(pszOut))
                IShellLinkW_GetPath(pLink, pszOut, cchOut, NULL, SLGP_RAWPATH);     /* see KeepRealPath */
            if (pszArgs != NULL)
                IShellLinkW_GetArguments(pLink, pszArgs, cchArgs);
        }
        IPersistFile_Release(pFile);
    }

    IShellLinkW_Release(pLink);
    return pszOut[0] != L'\0';
}

BOOL Shortcut_Read(const WCHAR *pszLinkFile, SHORTCUTDATA *pData)
{
    IShellLinkW *pLink;
    IPersistFile *pFile;
    int nShow = SW_SHOWNORMAL;
    BOOL fRead = FALSE;

    ZeroMemory(pData, sizeof(*pData));
    if (lstrcmpiW(PathFindExtensionW(pszLinkFile), L".lnk") != 0 ||
        FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&pLink)))
        return FALSE;

    if (SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
    {
        fRead = SUCCEEDED(IPersistFile_Load(pFile, pszLinkFile, STGM_READ));
        if (fRead)
        {
            /* %windir% and the like stay as they are, if there are any. */
            IShellLinkW_GetPath(pLink, pData->szProgram, ARRAYSIZE(pData->szProgram), NULL, SLGP_RAWPATH);
            IShellLinkW_GetArguments(pLink, pData->szArgs, ARRAYSIZE(pData->szArgs));
            IShellLinkW_GetWorkingDirectory(pLink, pData->szFolder, ARRAYSIZE(pData->szFolder));
            IShellLinkW_GetIconLocation(pLink, pData->szIconFile, ARRAYSIZE(pData->szIconFile), &pData->iIcon);
            IShellLinkW_GetHotkey(pLink, &pData->wKey);
            IShellLinkW_GetShowCmd(pLink, &nShow);
            pData->fMinimized = nShow == SW_SHOWMINNOACTIVE || nShow == SW_SHOWMINIMIZED || nShow == SW_MINIMIZE;
        }
        IPersistFile_Release(pFile);
    }
    IShellLinkW_Release(pLink);
    return fRead;
}

BOOL Shortcut_GetProgram(const WCHAR *pszLinkFile, WCHAR *pszProgram, int cchProgram, WCHAR *pszArgs, int cchArgs)
{
    WIN32_FIND_DATAW fd;

    return lstrcmpiW(PathFindExtensionW(pszLinkFile), L".lnk") == 0 &&
        ReadProgram(pszLinkFile, pszProgram, cchProgram, &fd, pszArgs, cchArgs);
}

BOOL Shortcut_IsSameProgram(const WCHAR *pszLinkFile, const WCHAR *pszOther)
{
    WCHAR szFirst[MAX_PATH], szSecond[MAX_PATH];
    WIN32_FIND_DATAW fd;

    return ReadProgram(pszLinkFile, szFirst, ARRAYSIZE(szFirst), &fd, NULL, 0) &&
        ReadProgram(pszOther, szSecond, ARRAYSIZE(szSecond), &fd, NULL, 0) && lstrcmpiW(szFirst, szSecond) == 0;
}

BOOL Shortcut_GetFolder(const WCHAR *pszLinkFile, WCHAR *pszOut, int cchOut)
{
    WIN32_FIND_DATAW fd;

    if (lstrcmpiW(PathFindExtensionW(pszLinkFile), L".lnk") != 0 || !ReadProgram(pszLinkFile, pszOut, cchOut, &fd, NULL, 0))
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

WORD Shortcut_ReadKey(const WCHAR *pszLinkFile)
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
    WORD wKey = Shortcut_ReadKey(pszLinkFile);
    BYTE fHeld = HIBYTE(wKey);

    *pvkKey = LOBYTE(wKey);
    *pfModifiers = (fHeld & HOTKEYF_SHIFT ? MOD_SHIFT : 0u) | (fHeld & HOTKEYF_CONTROL ? MOD_CONTROL : 0u) |
        (fHeld & HOTKEYF_ALT ? MOD_ALT : 0u);

    return *pvkKey != 0 && ((*pfModifiers & (MOD_CONTROL | MOD_ALT)) != 0 || (*pvkKey >= VK_F1 && *pvkKey <= VK_F24));
}
