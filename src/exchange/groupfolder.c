/*
 * GROUPFOLDER.C
 *   Groups as folders of shortcuts.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "groupfolder.h"
#include "shortcut.h"
#include "util.h"

#define DEPTH_MOST  8
#define ITEMS_MOST  1000

static const WCHAR c_szList[] = L"groups.ini";

/* ---- Out of a folder ---- */

typedef struct WALK {
    GROUPSOURCE *ps;
    WCHAR szList[MAX_PATH];         /* groups.ini */
    WCHAR szRoot[MAX_PATH];
    UINT  cFolders;
    SHORTCUTDATA data;              /* too much for the stack of each folder */
} WALK;

/* What is below the root, "" for the root itself. */
static const WCHAR *RelOf(const WALK *pw, const WCHAR *pszFolder)
{
    const WCHAR *psz = pszFolder + lstrlenW(pw->szRoot);

    return *psz == L'\\' ? psz + 1 : psz;
}

static BOOL AddItem(WALK *pw, GROUPREC *pg, const WCHAR *pszFile)
{
    WCHAR szLabel[MAX_PATH], szRest[ARRAYSIZE(pw->data.szArgs) + 2];
    GROUPITEM *pi;

    /* A web address has no more than its file; its picture may be on another computer. Other files are only copied. */
    if (lstrcmpiW(PathFindExtensionW(pszFile), L".lnk") != 0)
    {
        ZeroMemory(&pw->data, sizeof(pw->data));
        if (lstrcmpiW(PathFindExtensionW(pszFile), L".url") == 0)
            GetPrivateProfileStringW(L"InternetShortcut", L"IconFile", L"", pw->data.szIconFile,
                ARRAYSIZE(pw->data.szIconFile), pszFile);
    }
    else if (!Shortcut_Read(pszFile, &pw->data))
    {
        pg->cBad++;
        return TRUE;
    }
    Str_Copy(szLabel, ARRAYSIZE(szLabel), PathFindFileNameW(pszFile));
    PathRemoveExtensionW(szLabel);
    Str_Copy(szRest, ARRAYSIZE(szRest), pw->data.szArgs[0] != L'\0' ? L" " : L"");
    Str_Cat(szRest, ARRAYSIZE(szRest), pw->data.szArgs);

    pi = GroupRec_Add(pg);
    if (pi == NULL || !GroupRec_Set(&pi->pszLabel, szLabel) || !GroupRec_Set(&pi->pszFolder, pw->data.szFolder) ||
        !GroupRec_Set(&pi->pszIconFile, pw->data.szIconFile) || !GroupRec_Set(&pi->pszCopy, pszFile) ||
        (pw->data.szProgram[0] != L'\0' && !GroupRec_SetCommand(pi, pw->data.szProgram, szRest)))
        return FALSE;
    pi->iIcon = pw->data.iIcon;
    pi->wKey = pw->data.wKey;
    pi->fMinimized = pw->data.fMinimized;
    return TRUE;
}

/* Its place in the list, from 1; those that are not in it come after all others. */
static UINT PlaceOf(const WALK *pw, const WCHAR *pszSection, const WCHAR *pszFile)
{
    return GetPrivateProfileIntW(pszSection, pszFile, ITEMS_MOST + 1, pw->szList);
}

static int CompareFiles(const WCHAR *psz1, UINT u1, const WCHAR *psz2, UINT u2)
{
    return u1 != u2 ? (u1 < u2 ? -1 : 1) : StrCmpLogicalW(psz1, psz2);
}

static BOOL AddFolder(WALK *pw, const WCHAR *pszFolder, UINT nDepth);

/* The folders in this one, or the items: both are found with the same search. Of other files those that the list names. */
static BOOL AddWhatIsIn(WALK *pw, const WCHAR *pszFolder, GROUPREC *pg, const WCHAR *pszSection, UINT nDepth)
{
    WCHAR szPath[MAX_PATH];
    WIN32_FIND_DATAW *pfd = Mem_Alloc(sizeof(*pfd));
    HANDLE hFind = INVALID_HANDLE_VALUE;
    BOOL fDone = pfd != NULL;

    if (fDone && Path_Join(szPath, ARRAYSIZE(szPath), pszFolder, L"*"))
        hFind = FindFirstFileW(szPath, pfd);
    while (hFind != INVALID_HANDLE_VALUE && fDone)
    {
        BOOL fFolder = (pfd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        const WCHAR *pszExt = PathFindExtensionW(pfd->cFileName);

        if (Path_Join(szPath, ARRAYSIZE(szPath), pszFolder, pfd->cFileName))
        {
            if (pg == NULL && fFolder && !(pfd->dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
                lstrcmpW(pfd->cFileName, L".") != 0 && lstrcmpW(pfd->cFileName, L"..") != 0)
                fDone = AddFolder(pw, szPath, nDepth + 1);
            else if (pg != NULL && !fFolder && (lstrcmpiW(pszExt, L".lnk") == 0 || lstrcmpiW(pszExt, L".url") == 0 ||
                PlaceOf(pw, pszSection, pfd->cFileName) <= ITEMS_MOST))
            {
                if (pg->cItems < ITEMS_MOST)
                    fDone = AddItem(pw, pg, szPath);
                else
                    pg->cBad++;
            }
        }
        if (!FindNextFileW(hFind, pfd))
            break;
    }
    if (hFind != INVALID_HANDLE_VALUE)
        FindClose(hFind);
    Mem_Free(pfd);
    return fDone;
}

/* In the order of the list; x is the place here. */
static void PutInOrder(const WALK *pw, GROUPREC *pg, const WCHAR *pszSection)
{
    GROUPITEM item;
    UINT i, j;

    for (i = 0; i < pg->cItems; i++)
        pg->pItems[i].uRow = PlaceOf(pw, pszSection, PathFindFileNameW(pg->pItems[i].pszCopy));
    for (i = 1; i < pg->cItems; i++)
    {
        item = pg->pItems[i];
        for (j = i; j > 0 && CompareFiles(item.pszLabel, item.uRow, pg->pItems[j - 1].pszLabel, pg->pItems[j - 1].uRow) < 0; j--)
            pg->pItems[j] = pg->pItems[j - 1];
        pg->pItems[j] = item;
    }
}

static BOOL AddFolder(WALK *pw, const WCHAR *pszFolder, UINT nDepth)
{
    const WCHAR *pszRel = RelOf(pw, pszFolder);
    WCHAR szSection[MAX_PATH], szTitle[MAX_PATH];
    GROUPREC *pg;
    WCHAR *psz;

    if (nDepth > DEPTH_MOST || pw->cFolders >= FOLDERS_MOST || GroupSource_IsFull(pw->ps))
    {
        pw->ps->fMore = TRUE;
        return TRUE;
    }
    pw->cFolders++;
    Str_Copy(szSection, ARRAYSIZE(szSection), pszRel[0] != L'\0' ? pszRel : PathFindFileNameW(pszFolder));
    pg = GroupRec_New();
    if (pg == NULL || !AddWhatIsIn(pw, pszFolder, pg, szSection, nDepth))
    {
        GroupRec_Free(pg);
        return FALSE;
    }

    /* A folder that has only folders in it is no group; one that is in the list is, even if it is empty. */
    GetPrivateProfileStringW(szSection, L"Name*", L"", szTitle, ARRAYSIZE(szTitle), pw->szList);
    if (pg->cItems + pg->cBad > 0 || szTitle[0] != L'\0')
    {
        if (szTitle[0] == L'\0')
            Str_Copy(szTitle, ARRAYSIZE(szTitle), szSection);
        for (psz = szTitle; (psz = StrChrW(psz, L'\\')) != NULL; )
            *psz = L',';
        PutInOrder(pw, pg, szSection);
        if (!GroupRec_Set(&pg->pszTitle, szTitle))
        {
            GroupRec_Free(pg);
            return FALSE;
        }
        if (!GroupSource_AddReady(pw->ps, pg))
            return FALSE;
    }
    else
        GroupRec_Free(pg);
    return AddWhatIsIn(pw, pszFolder, NULL, szSection, nDepth);
}

BOOL GroupFolder_AddGroups(GROUPSOURCE *ps, const WCHAR *pszFolder)
{
    WALK *pw = Mem_Alloc(sizeof(*pw));
    BOOL fDone = pw != NULL;

    if (fDone)
    {
        pw->ps = ps;
        Str_Copy(pw->szRoot, ARRAYSIZE(pw->szRoot), pszFolder);
        PathRemoveBackslashW(pw->szRoot);
        if (!Path_Join(pw->szList, ARRAYSIZE(pw->szList), pw->szRoot, c_szList))
            pw->szList[0] = L'\0';
        fDone = AddFolder(pw, pw->szRoot, 0);
    }
    Mem_Free(pw);
    return fDone;
}

/* ---- Into a folder ---- */

/* Every folder on the way to it. */
static BOOL MakeFolders(WCHAR *pszPath, UINT cchRoot)
{
    WCHAR *psz = pszPath + cchRoot + 1;

    while ((psz = StrChrW(psz, L'\\')) != NULL)
    {
        *psz = L'\0';
        CreateDirectoryW(pszPath, NULL);
        *psz++ = L'\\';
    }
    return CreateDirectoryW(pszPath, NULL) || PathIsDirectoryW(pszPath);
}

/* Without the mark at its beginning Windows would write the list in the letters of this computer only. */
static void MakeList(const WCHAR *pszList)
{
    static const WCHAR c_chMark = 0xFEFF;
    HANDLE hFile = CreateFileW(pszList, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD cb;

    if (hFile == INVALID_HANDLE_VALUE)
        return;
    WriteFile(hFile, &c_chMark, sizeof(c_chMark), &cb, NULL);
    CloseHandle(hFile);
}

/* Another one of that name may be there, out of the Start Menu of all users: then it gets a number. pszOut has MAX_PATH. */
static BOOL CopyBeside(const WCHAR *pszFrom, const WCHAR *pszFolder, WCHAR *pszOut)
{
    WCHAR szName[MAX_PATH], szNew[MAX_PATH + 16];
    const WCHAR *pszExt = PathFindExtensionW(pszFrom);
    UINT n;

    Str_Copy(szName, ARRAYSIZE(szName), PathFindFileNameW(pszFrom));
    PathRemoveExtensionW(szName);
    for (n = 1; n < 1000; n++)
    {
        if (n == 1)
            wnsprintfW(szNew, ARRAYSIZE(szNew), L"%s%s", szName, pszExt);
        else
            wnsprintfW(szNew, ARRAYSIZE(szNew), L"%s (%u)%s", szName, n, pszExt);
        if (!Path_Join(pszOut, MAX_PATH, pszFolder, szNew))
            return FALSE;
        if (CopyFileW(pszFrom, pszOut, TRUE))
            return TRUE;
        if (GetLastError() != ERROR_FILE_EXISTS)
            return FALSE;
    }
    return FALSE;
}

BOOL GroupFolder_Write(const PMGROUP *pg, const WCHAR *pszFolder, UINT *pcLeft)
{
    const WCHAR *pszRel = pg->pszRel;
    WCHAR szGroup[MAX_PATH], szFile[MAX_PATH], szList[MAX_PATH], szNumber[16], szRoot[32] = L"Main";
    UINT i, n = 2;

    /* The one that has no folder of its own gets one that no other has. */
    while (pg->pszRel[0] == L'\0' && Model_FindAny(szRoot) != NULL && n < 1000)
        wnsprintfW(szRoot, ARRAYSIZE(szRoot), L"Main (%u)", n++);
    if (pg->pszRel[0] == L'\0')
        pszRel = szRoot;

    *pcLeft = 0;
    if (!Path_Join(szGroup, ARRAYSIZE(szGroup), pszFolder, pszRel) || !MakeFolders(szGroup, lstrlenW(pszFolder)) ||
        !Path_Join(szList, ARRAYSIZE(szList), pszFolder, c_szList))
        return FALSE;
    MakeList(szList);

    /* No file has a "*" in its name. */
    if (!WritePrivateProfileStringW(pszRel, L"Name*", pg->pszName, szList))
        return FALSE;
    for (i = 0; i < pg->cItems; i++)
    {
        if (pg->pItems[i].fPlace || PathIsDirectoryW(pg->pItems[i].pszPath) ||
            !CopyBeside(pg->pItems[i].pszPath, szGroup, szFile))
        {
            (*pcLeft)++;
            continue;
        }
        wnsprintfW(szNumber, ARRAYSIZE(szNumber), L"%u", i + 1);
        WritePrivateProfileStringW(pszRel, PathFindFileNameW(szFile), szNumber, szList);
    }
    WritePrivateProfileStringW(NULL, NULL, NULL, szList);
    return TRUE;
}
