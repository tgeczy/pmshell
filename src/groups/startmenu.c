/*
 * STARTMENU.C
 *   The Start Menu as the store of the groups.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "shortcut.h"
#include "startmenu.h"
#include "itemorder.h"
#include "util.h"

/* The two Programs folders that are read as one. */
enum { ROOT_USER, ROOT_COMMON, ROOT_COUNT };

#define NAME_CCH    260

static WCHAR s_szRoots[ROOT_COUNT][MAX_PATH];
static WCHAR s_szStartup[2][MAX_PATH];
static BOOL  s_fRootsGiven;     /* StartMenu_SetRoots chose the folders */

void StartMenu_SetRoots(const WCHAR *pszUserRoot, const WCHAR *pszCommonRoot)
{
    Str_Copy(s_szRoots[ROOT_USER], MAX_PATH, pszUserRoot ? pszUserRoot : L"");
    Str_Copy(s_szRoots[ROOT_COMMON], MAX_PATH, pszCommonRoot ? pszCommonRoot : L"");
    Path_Join(s_szStartup[ROOT_USER], MAX_PATH, s_szRoots[ROOT_USER], L"Startup");
    Path_Join(s_szStartup[ROOT_COMMON], MAX_PATH, s_szRoots[ROOT_COMMON], L"Startup");
    s_fRootsGiven = TRUE;
}

void StartMenu_Init(void)
{
    if (s_fRootsGiven)
        return;

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_PROGRAMS, NULL, SHGFP_TYPE_CURRENT, s_szRoots[ROOT_USER])))
        s_szRoots[ROOT_USER][0] = L'\0';

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_COMMON_PROGRAMS, NULL, SHGFP_TYPE_CURRENT, s_szRoots[ROOT_COMMON])))
        s_szRoots[ROOT_COMMON][0] = L'\0';

    /* Its name depends on the language of Windows, so Windows is asked. */
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_STARTUP, NULL, SHGFP_TYPE_CURRENT, s_szStartup[ROOT_USER])))
        s_szStartup[ROOT_USER][0] = L'\0';

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_COMMON_STARTUP, NULL, SHGFP_TYPE_CURRENT, s_szStartup[ROOT_COMMON])))
        s_szStartup[ROOT_COMMON][0] = L'\0';
}

void StartMenu_GetRoot(BOOL fCommon, WCHAR *pszOut, UINT cchOut)
{
    Str_Copy(pszOut, cchOut, s_szRoots[fCommon ? ROOT_COMMON : ROOT_USER]);
}

/* ---- Reading ---- */

static BOOL IsDots(const WCHAR *pszName)
{
    return pszName[0] == L'.' &&
        (pszName[1] == L'\0' || (pszName[1] == L'.' && pszName[2] == L'\0'));
}

/* A folder that becomes a group. Links to other folders are not followed. */
static BOOL IsGroupFolder(const WIN32_FIND_DATAW *pfd)
{
    return (pfd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
        !(pfd->dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
        !IsDots(pfd->cFileName);
}

/* Hidden files such as desktop.ini are not shown. */
static BOOL IsShown(const WIN32_FIND_DATAW *pfd)
{
    return !(pfd->dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) && !IsDots(pfd->cFileName) &&
        lstrcmpiW(pfd->cFileName, L"desktop.ini") != 0;
}

/* A file that becomes an item. */
static BOOL IsItemFile(const WIN32_FIND_DATAW *pfd)
{
    return !(pfd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && IsShown(pfd);
}

/* The name the shell shows for a file or folder: translated, no ".lnk". */
static void GetDisplayName(const WCHAR *pszPath, const WCHAR *pszFallback, WCHAR *pszOut, UINT cchOut)
{
    SHFILEINFOW sfi;

    if (SHGetFileInfoW(pszPath, 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME) && sfi.szDisplayName[0] != L'\0')
        Str_Copy(pszOut, cchOut, sfi.szDisplayName);
    else
        Str_Copy(pszOut, cchOut, pszFallback);
}

/*
 * Some installers put the same shortcut in the user's own Start Menu and
 * in that of all users. One is enough: the user's, which comes first, also
 * if the user has changed it since.
 */
static BOOL IsThereAlready(const PMGROUP *pg, const WCHAR *pszPath, const WCHAR *pszFile)
{
    UINT i;

    if (lstrcmpiW(PathFindExtensionW(pszFile), L".lnk") != 0)
        return FALSE;

    for (i = 0; i < pg->cItems; i++)
    {
        const WCHAR *pszOther = pg->pItems[i].pszPath;

        if (lstrcmpiW(PathFindFileNameW(pszOther), pszFile) == 0 && Shortcut_IsSameProgram(pszPath, pszOther))
            return TRUE;
    }

    return FALSE;
}

static void AddItemFile(PMGROUP *pg, const WCHAR *pszDir, const WCHAR *pszFile, BOOL fWholeName)
{
    WCHAR szPath[MAX_PATH];
    WCHAR szName[NAME_CCH];

    if (!Path_Join(szPath, ARRAYSIZE(szPath), pszDir, pszFile) || IsThereAlready(pg, szPath, pszFile))
        return;

    if (fWholeName)
        Str_Copy(szName, ARRAYSIZE(szName), pszFile);
    else
        GetDisplayName(szPath, pszFile, szName, ARRAYSIZE(szName));
    Model_AddItem(pg, szName, szPath);
}

/* The group of a folder; both Programs folders share one group per folder. */
static PMGROUP *GetGroup(PMMODEL *pm, const WCHAR *pszRel, const WCHAR *pszName)
{
    PMGROUP *pg = Model_FindGroup(pm, pszRel);

    return pg ? pg : Model_AddGroup(pm, pszRel, pszName);
}

static void ScanFolder(PMMODEL *pm, int iRoot, const WCHAR *pszRel, const WCHAR *pszName);

/* Goes into a folder below pszDir. A nested group is named "Parent, Child". */
static void ScanSubfolder(PMMODEL *pm, int iRoot, const WCHAR *pszRel, const WCHAR *pszName,
    const WCHAR *pszDir, const WCHAR *pszFolder)
{
    WCHAR szPath[MAX_PATH];
    WCHAR szChildRel[MAX_PATH];
    WCHAR szShown[NAME_CCH];
    WCHAR szChildName[NAME_CCH];

    Path_Join(szPath, ARRAYSIZE(szPath), pszDir, pszFolder);
    Path_Join(szChildRel, ARRAYSIZE(szChildRel), pszRel, pszFolder);
    GetDisplayName(szPath, pszFolder, szShown, ARRAYSIZE(szShown));

    if (pszRel[0] == L'\0')
        Str_Copy(szChildName, ARRAYSIZE(szChildName), szShown);
    else
        wnsprintfW(szChildName, ARRAYSIZE(szChildName), L"%s, %s", pszName, szShown);

    ScanFolder(pm, iRoot, szChildRel, szChildName);
}

/*
 * Reads one folder and everything below it. A folder is a group when it
 * holds items, or when it is empty; a folder that only holds other
 * folders is not, its folders are.
 */
static void ScanFolder(PMMODEL *pm, int iRoot, const WCHAR *pszRel, const WCHAR *pszName)
{
    WCHAR szDir[MAX_PATH];
    WCHAR szPattern[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;
    PMGROUP *pg = NULL;
    BOOL fHasFolders = FALSE;

    /* Cut short, the path would be the folder's own, and lead into it for ever. */
    if (!Path_Join(szDir, ARRAYSIZE(szDir), s_szRoots[iRoot], pszRel) ||
        !Path_Join(szPattern, ARRAYSIZE(szPattern), szDir, L"*"))
        return;

    hFind = FindFirstFileW(szPattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do
    {
        if (IsGroupFolder(&fd))
        {
            fHasFolders = TRUE;
            ScanSubfolder(pm, iRoot, pszRel, pszName, szDir, fd.cFileName);
        }
        else if (IsItemFile(&fd))
        {
            if (pg == NULL)
                pg = GetGroup(pm, pszRel, pszName);

            if (pg != NULL)
                AddItemFile(pg, szDir, fd.cFileName, FALSE);
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);

    if (pg == NULL && (!fHasFolders || pszRel[0] == L'\0'))
        GetGroup(pm, pszRel, pszName);
}

void StartMenu_Scan(PMMODEL *pm)
{
    WCHAR szMain[NAME_CCH];
    int iRoot;
    UINT i;

    Str_Copy(szMain, ARRAYSIZE(szMain), Str_Load(IDS_MAINGROUP));

    for (iRoot = 0; iRoot < ROOT_COUNT; iRoot++)
    {
        if (s_szRoots[iRoot][0] != L'\0')
            ScanFolder(pm, iRoot, L"", szMain);
    }

    for (i = 0; i < pm->cGroups; i++)
        ItemOrder_Sort(pm->ppGroups[i]);

    Model_SortGroups(pm);
}

/* "Calculator.lnk" and the like, whose end Windows never shows. */
static BOOL IsShortcut(const WCHAR *pszFile)
{
    const WCHAR *pszExt = PathFindExtensionW(pszFile);

    return lstrcmpiW(pszExt, L".lnk") == 0 || lstrcmpiW(pszExt, L".url") == 0 || lstrcmpiW(pszExt, L".pif") == 0;
}

void StartMenu_ReadFolder(PMGROUP *pg, const WCHAR *pszDir, BOOL fAll)
{
    WCHAR szPattern[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;

    if (pszDir[0] == L'\0' || !Path_Join(szPattern, ARRAYSIZE(szPattern), pszDir, L"*"))
        return;

    hFind = FindFirstFileW(szPattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do
    {
        BOOL fFolder = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

        if (fAll ? IsShown(&fd) : IsItemFile(&fd))
            AddItemFile(pg, pszDir, fd.cFileName, fAll && !fFolder && !IsShortcut(fd.cFileName));
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

void StartMenu_RescanGroup(PMGROUP *pg)
{
    WCHAR szDir[MAX_PATH];
    int iRoot;

    Model_ClearItems(pg);

    for (iRoot = 0; iRoot < ROOT_COUNT; iRoot++)
    {
        if (s_szRoots[iRoot][0] != L'\0' && Path_Join(szDir, ARRAYSIZE(szDir), s_szRoots[iRoot], pg->pszRel))
            StartMenu_ReadFolder(pg, szDir, FALSE);
    }

    ItemOrder_Sort(pg);
}

/* ---- Writing ---- */

static BOOL EnsureFolder(const WCHAR *pszDir)
{
    int nResult = SHCreateDirectoryExW(NULL, pszDir, NULL);

    return nResult == ERROR_SUCCESS || nResult == ERROR_ALREADY_EXISTS || nResult == ERROR_FILE_EXISTS;
}

BOOL StartMenu_GetUserFolder(const PMGROUP *pg, WCHAR *pszOut, UINT cchOut)
{
    if (s_szRoots[ROOT_USER][0] == L'\0')
        return FALSE;

    Path_Join(pszOut, cchOut, s_szRoots[ROOT_USER], pg->pszRel);
    return EnsureFolder(pszOut);
}

BOOL StartMenu_GetStartupFolder(BOOL fCommon, WCHAR *pszOut, UINT cchOut)
{
    const WCHAR *pszFolder = s_szStartup[fCommon ? ROOT_COMMON : ROOT_USER];

    if (pszFolder[0] == L'\0')
        return FALSE;

    Str_Copy(pszOut, cchOut, pszFolder);
    return fCommon || EnsureFolder(pszOut);
}

BOOL StartMenu_CreateGroupFolder(const WCHAR *pszRel)
{
    WCHAR szDir[MAX_PATH];

    if (s_szRoots[ROOT_USER][0] == L'\0')
        return FALSE;

    Path_Join(szDir, ARRAYSIZE(szDir), s_szRoots[ROOT_USER], pszRel);
    return EnsureFolder(szDir);
}

BOOL StartMenu_FindFolder(const WCHAR *pszRel, BOOL fCommon, WCHAR *pszOut, UINT cchOut)
{
    const WCHAR *pszRoot = s_szRoots[fCommon ? ROOT_COMMON : ROOT_USER];

    if (pszRoot[0] == L'\0' || pszRel[0] == L'\0')
        return FALSE;

    /* Cut short, it could be the path of another folder. */
    return Path_Join(pszOut, cchOut, pszRoot, pszRel) && PathIsDirectoryW(pszOut);
}

/* What comes after the folder in the path, or NULL if the file is not in it. */
static const WCHAR *PartBelow(const WCHAR *pszPath, const WCHAR *pszRoot)
{
    int cch = lstrlenW(pszRoot);

    return cch > 0 && StrCmpNIW(pszPath, pszRoot, cch) == 0 && pszPath[cch] == L'\\' ? pszPath + cch + 1 : NULL;
}

int StartMenu_WhoseIs(const WCHAR *pszPath)
{
    WCHAR szOther[MAX_PATH];
    const WCHAR *pszRel = PartBelow(pszPath, s_szRoots[ROOT_USER]);

    if (pszRel == NULL)
        return PartBelow(pszPath, s_szRoots[ROOT_COMMON]) != NULL ? WHOSE_EVERYONES : WHOSE_NOBODYS;

    if (s_szRoots[ROOT_COMMON][0] == L'\0' || !Path_Join(szOther, ARRAYSIZE(szOther), s_szRoots[ROOT_COMMON], pszRel))
        return WHOSE_YOURS;

    return Shortcut_IsSameProgram(pszPath, szOther) ? WHOSE_BOTH : WHOSE_YOURS;
}

int StartMenu_LookInside(const PMGROUP *pg, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szPath[MAX_PATH];
    WCHAR szPattern[MAX_PATH];
    WCHAR szShown[NAME_CCH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;
    BOOL fFound = FALSE;
    BOOL fAll;
    int fCommon;

    pszOut[0] = L'\0';

    for (fCommon = 0; fCommon < 2 && !fFound; fCommon++)
    {
        if (!StartMenu_FindFolder(pg->pszRel, fCommon, szPath, ARRAYSIZE(szPath)))
            continue;

        /* What cannot be read is not empty: it may be about to be deleted for good. */
        if (!Path_Join(szPattern, ARRAYSIZE(szPattern), szPath, L"*"))
            return INSIDE_UNKNOWN;
        hFind = FindFirstFileW(szPattern, &fd);
        if (hFind == INVALID_HANDLE_VALUE)
            return INSIDE_UNKNOWN;

        do
            fFound = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !IsDots(fd.cFileName);
        while (!fFound && FindNextFileW(hFind, &fd));

        fAll = fFound || GetLastError() == ERROR_NO_MORE_FILES;
        FindClose(hFind);
        if (!fAll)
            return INSIDE_UNKNOWN;
    }

    if (fFound)
    {
        Path_Join(szPath, ARRAYSIZE(szPath), szPath, fd.cFileName);
        GetDisplayName(szPath, fd.cFileName, szShown, ARRAYSIZE(szShown));
        wnsprintfW(pszOut, (int)cchOut, L"%s, %s", pg->pszName, szShown);
    }

    return fFound ? INSIDE_GROUP : INSIDE_NOTHING;
}

BOOL StartMenu_IsFixed(const WCHAR *pszRel)
{
    WCHAR szDir[MAX_PATH];
    int iRoot;

    if (pszRel[0] == L'\0')
        return TRUE;

    for (iRoot = 0; iRoot < ROOT_COUNT; iRoot++)
    {
        Path_Join(szDir, ARRAYSIZE(szDir), s_szRoots[iRoot], pszRel);
        if (lstrcmpiW(szDir, s_szStartup[iRoot]) == 0)
            return TRUE;
    }

    return FALSE;
}

BOOL StartMenu_IsNamedByWindows(const WCHAR *pszRel)
{
    WCHAR szFile[MAX_PATH];
    WCHAR szName[MAX_PATH];
    int fCommon;

    for (fCommon = 0; fCommon < 2; fCommon++)
    {
        if (!StartMenu_FindFolder(pszRel, fCommon, szFile, ARRAYSIZE(szFile)))
            continue;

        Path_Join(szFile, ARRAYSIZE(szFile), szFile, L"desktop.ini");
        if (GetPrivateProfileStringW(L".ShellClassInfo", L"LocalizedResourceName", L"",
            szName, ARRAYSIZE(szName), szFile) != 0)
            return TRUE;
    }

    return FALSE;
}
