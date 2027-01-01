/*
 * GROUPIN.C
 *   An old group becomes a new one of the Start Menu.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "groupin.h"
#include "itemorder.h"
#include "safename.h"
#include "settings.h"
#include "shortcut.h"
#include "startmenu.h"
#include "util.h"

#define PROGRAM_CCH     1024
#define COMPARE_CB      0x10000     /* more than any shortcut has */
#define NAMES_MOST      999
#define LABEL_CCH       128
#define GROUPNAME_CCH   (MAX_PATH / 2)      /* as in groupops.c */

/* ---- Where the programs are ---- */

/* "CALC.EXE", without any path. */
static BOOL IsBare(const WCHAR *pszProgram)
{
    return StrPBrkW(pszProgram, L"\\/:%") == NULL;
}

BOOL GroupIn_Complete(GROUPREC *pg)
{
    WCHAR *pszProgram = Mem_Alloc(PROGRAM_CCH * sizeof(WCHAR));
    BOOL fDone = pszProgram != NULL;
    UINT i;

    for (i = 0; fDone && i < pg->cItems; i++)
    {
        GROUPITEM *pi = &pg->pItems[i];
        const WCHAR *pszRest = GroupRec_SplitCommand(pi->pszCommand, pszProgram, PROGRAM_CCH);

        if (IsBare(pszProgram) && !IsBare(pi->pszIconFile) &&
            lstrcmpiW(PathFindFileNameW(pi->pszIconFile), pszProgram) == 0)
            fDone = GroupRec_SetCommand(pi, pi->pszIconFile, pszRest);
    }
    Mem_Free(pszProgram);
    return fDone;
}

/* TRUE if the path is this folder or below it, and then it is another one. pszOut has PROGRAM_CCH. */
static BOOL Replaced(const WCHAR *pszPath, const WCHAR *pszFrom, const WCHAR *pszTo, WCHAR *pszOut)
{
    int cch = lstrlenW(pszFrom);

    if (cch == 0 || StrCmpNIW(pszPath, pszFrom, cch) != 0 || (pszPath[cch] != L'\0' && pszPath[cch] != L'\\') ||
        lstrlenW(pszTo) + lstrlenW(pszPath + cch) >= PROGRAM_CCH)
        return FALSE;
    Str_Copy(pszOut, PROGRAM_CCH, pszTo);
    Str_Cat(pszOut, PROGRAM_CCH, pszPath + cch);
    return TRUE;
}

UINT GroupIn_ReplaceFolder(GROUPREC *pg, const WCHAR *pszFrom, const WCHAR *pszTo)
{
    WCHAR szFrom[MAX_PATH], szTo[MAX_PATH];
    WCHAR *pszNew = Mem_Alloc(PROGRAM_CCH * sizeof(WCHAR));
    WCHAR *pszProgram = Mem_Alloc(PROGRAM_CCH * sizeof(WCHAR));
    UINT i, c = 0;

    /* "C:\" too is without its backslash here: what follows it has one. */
    Str_Copy(szFrom, ARRAYSIZE(szFrom), pszFrom);
    Str_Copy(szTo, ARRAYSIZE(szTo), pszTo);
    StrTrimW(szFrom, L" \"");
    StrTrimW(szTo, L" \"");
    if (szFrom[0] != L'\0' && szFrom[lstrlenW(szFrom) - 1] == L'\\')
        szFrom[lstrlenW(szFrom) - 1] = L'\0';
    if (szTo[0] != L'\0' && szTo[lstrlenW(szTo) - 1] == L'\\')
        szTo[lstrlenW(szTo) - 1] = L'\0';

    for (i = 0; pszNew != NULL && pszProgram != NULL && szTo[0] != L'\0' && i < pg->cItems; i++)
    {
        GROUPITEM *pi = &pg->pItems[i];
        const WCHAR *pszRest = GroupRec_SplitCommand(pi->pszCommand, pszProgram, PROGRAM_CCH);
        BOOL fChanged = Replaced(pszProgram, szFrom, szTo, pszNew) && GroupRec_SetCommand(pi, pszNew, pszRest);

        fChanged |= Replaced(pi->pszFolder, szFrom, szTo, pszNew) && GroupRec_Set(&pi->pszFolder, pszNew);
        fChanged |= Replaced(pi->pszIconFile, szFrom, szTo, pszNew) && GroupRec_Set(&pi->pszIconFile, pszNew);
        c += fChanged ? 1 : 0;

        /* The file itself still has the old one. */
        if (fChanged)
        {
            Mem_Free(pi->pszCopy);
            pi->pszCopy = NULL;
        }
    }
    Mem_Free(pszNew);
    Mem_Free(pszProgram);
    return c;
}

/* \\SERVER, and a drive that is one. */
static BOOL IsRemote(const WCHAR *psz)
{
    WCHAR szRoot[] = L"?:\\";

    if ((psz[0] == L'\\' || psz[0] == L'/') && (psz[1] == L'\\' || psz[1] == L'/'))
        return TRUE;
    if (psz[0] == L'\0' || psz[1] != L':')
        return FALSE;
    szRoot[0] = psz[0];
    return GetDriveTypeW(szRoot) == DRIVE_REMOTE;
}

/* A name alone: the program that Windows knows by it. pszOut has MAX_PATH. */
static BOOL FindBare(const WCHAR *pszProgram, WCHAR *pszOut)
{
    if (pszProgram[0] == L'\0' || lstrlenW(pszProgram) >= MAX_PATH)
        return FALSE;
    Shortcut_FindProgram(pszProgram, pszOut, MAX_PATH);
    return !PathIsRelativeW(pszOut);
}

static BOOL IsThere(const WCHAR *pszFile)
{
    DWORD dwAttributes;
    UINT uErrorMode = SetErrorMode(SEM_FAILCRITICALERRORS);

    /* A drive with nothing in it would bring up a question of Windows. */
    SetErrorMode(uErrorMode | SEM_FAILCRITICALERRORS);
    dwAttributes = GetFileAttributesW(pszFile);
    SetErrorMode(uErrorMode);
    return dwAttributes != INVALID_FILE_ATTRIBUTES && !(dwAttributes & FILE_ATTRIBUTE_DIRECTORY);
}

BOOL GroupIn_LookAt(const GROUPITEM *pi, TAKEITEM *pt)
{
    WCHAR szFull[PROGRAM_CCH], szFound[MAX_PATH];
    WCHAR *pszProgram = Mem_Alloc(PROGRAM_CCH * sizeof(WCHAR));

    Mem_Free(pt->pszProgram);
    pt->pszProgram = NULL;
    pt->nState = ITEM_MISSING;
    if (pszProgram == NULL)
        return FALSE;

    GroupRec_SplitCommand(pi->pszCommand, pszProgram, PROGRAM_CCH);
    if (!Path_Expand(pszProgram, szFull, ARRAYSIZE(szFull)))
        szFull[0] = L'\0';

    if (szFull[0] == L'\0')
        pt->nState = pi->pszCopy != NULL ? ITEM_READY : ITEM_BARE;
    else if (IsRemote(szFull) || IsRemote(pi->pszFolder) || IsRemote(pi->pszIconFile))
        pt->nState = ITEM_REMOTE;
    else if (!PathIsRelativeW(szFull))
        pt->nState = IsThere(szFull) ? ITEM_READY : ITEM_MISSING;
    else if (IsBare(pszProgram) && FindBare(pszProgram, szFound))
    {
        pt->nState = ITEM_FOUND;
        Str_Copy(pszProgram, PROGRAM_CCH, szFound);
    }
    else
        pt->nState = ITEM_BARE;

    /* Windows would make "Desktop\\OLD.EXE" of a name that it does not know. */
    if (pi->pszCopy == NULL && PathIsRelativeW(pszProgram) && StrChrW(pszProgram, L'%') == NULL)
        pt->nState = ITEM_BARE;
    if (pt->nState != ITEM_BARE)
        pt->pszProgram = Str_Dup(pszProgram);
    Mem_Free(pszProgram);
    return pt->nState == ITEM_BARE || pt->pszProgram != NULL;
}

/* ---- The new group ---- */

static BOOL IsTaken(const WCHAR *pszName)
{
    WCHAR szFolder[MAX_PATH];

    return StartMenu_FindFolder(pszName, FALSE, szFolder, ARRAYSIZE(szFolder)) ||
        StartMenu_FindFolder(pszName, TRUE, szFolder, ARRAYSIZE(szFolder)) ||
        Model_FindAny(pszName) != NULL;
}

/* PMShell has a group Main of its own, which is no folder with that name. */
static BOOL IsSpecial(const WCHAR *pszName)
{
    return StartMenu_IsFixed(pszName) || lstrcmpiW(pszName, L"Main") == 0 || lstrcmpiW(pszName, L"Startup") == 0;
}

BOOL GroupIn_GetName(const WCHAR *pszTitle, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szName[GROUPNAME_CCH - 8];
    UINT n;

    Str_Copy(szName, ARRAYSIZE(szName) - 16, pszTitle);
    StrTrimW(szName, L" \t");
    if (szName[0] == L'\0')
        Str_Copy(szName, ARRAYSIZE(szName), Str_Load(IDS_IMPORT_NONAME));
    SafeName_Make(szName, ARRAYSIZE(szName));
    if (IsSpecial(szName))
        Str_Cat(szName, ARRAYSIZE(szName), Str_Load(IDS_IMPORT_IMPORTED));

    Str_Copy(pszOut, cchOut, szName);
    for (n = 2; IsTaken(pszOut) && n <= NAMES_MOST; n++)
        wnsprintfW(pszOut, cchOut, L"%s (%u)", szName, n);
    return !IsTaken(pszOut);
}

/* The label of an item as the name of its file, without the end. */
static void GetFileLabel(const GROUPITEM *pi, WCHAR *pszOut)
{
    Str_Copy(pszOut, LABEL_CCH, pi->pszLabel);
    StrTrimW(pszOut, L" \t");
    if (pszOut[0] == L'\0')
        Str_Copy(pszOut, LABEL_CCH, Str_Load(IDS_IMPORT_NONAME));
    SafeName_Make(pszOut, LABEL_CCH);
}

static const WCHAR *ArgsOf(const GROUPITEM *pi)
{
    static WCHAR s_szProgram[PROGRAM_CCH];
    const WCHAR *psz = GroupRec_SplitCommand(pi->pszCommand, s_szProgram, ARRAYSIZE(s_szProgram));

    while (*psz == L' ')
        psz++;
    return psz;
}

/* Without one a program starts where it is. */
static BOOL IsSameFolder(const WCHAR *psz, const WCHAR *pszOther, const WCHAR *pszProgram)
{
    WCHAR szOwn[MAX_PATH], sz[MAX_PATH], szOther[MAX_PATH];

    Str_Copy(szOwn, ARRAYSIZE(szOwn), pszProgram);
    PathRemoveFileSpecW(szOwn);
    Str_Copy(sz, ARRAYSIZE(sz), psz[0] != L'\0' ? psz : szOwn);
    Str_Copy(szOther, ARRAYSIZE(szOther), pszOther[0] != L'\0' ? pszOther : szOwn);
    PathRemoveBackslashW(sz);
    PathRemoveBackslashW(szOther);
    return lstrcmpiW(sz, szOther) == 0;
}

static BOOL IsSameStart(const GROUPITEM *pi, const TAKEITEM *pt, const WCHAR *pszProgram, const WCHAR *pszArgs,
    const WCHAR *pszFolder)
{
    return pt->pszProgram != NULL && pszProgram != NULL && pszProgram[0] != L'\0' &&
        lstrcmpiW(pt->pszProgram, pszProgram) == 0 && lstrcmpW(ArgsOf(pi), pszArgs) == 0 &&
        IsSameFolder(pi->pszFolder, pszFolder, pszProgram);
}

/* A web address, or a shortcut to an app: small files, and if it is the same, then to the last byte. */
static BOOL IsSameFile(const WCHAR *psz, const WCHAR *pszOther)
{
    BYTE *pb = Mem_Alloc(2 * COMPARE_CB);
    HANDLE hFile = CreateFileW(psz, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    HANDLE hOther = CreateFileW(pszOther, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD cb = 0, cbOther = 0;
    BOOL fSame = pb != NULL && hFile != INVALID_HANDLE_VALUE && hOther != INVALID_HANDLE_VALUE &&
        ReadFile(hFile, pb, COMPARE_CB, &cb, NULL) && ReadFile(hOther, pb + COMPARE_CB, COMPARE_CB, &cbOther, NULL) &&
        cb == cbOther && cb > 0 && cb < COMPARE_CB;
    DWORD i;

    for (i = 0; fSame && i < cb; i++)
        fSame = pb[i] == pb[COMPARE_CB + i];
    if (hFile != INVALID_HANDLE_VALUE)
        CloseHandle(hFile);
    if (hOther != INVALID_HANDLE_VALUE)
        CloseHandle(hOther);
    Mem_Free(pb);
    return fSame;
}

static BOOL HasSameName(const GROUPITEM *pi, const GROUPITEM *piOther)
{
    WCHAR szLabel[LABEL_CCH], szOther[LABEL_CCH];

    GetFileLabel(pi, szLabel);
    GetFileLabel(piOther, szOther);
    return lstrcmpiW(szLabel, szOther) == 0;
}

void GroupIn_CompareTwo(const GROUPITEM *piFirst, const TAKEITEM *ptFirst, const GROUPITEM *pi, TAKEITEM *pt)
{
    static WCHAR s_szArgs[PROGRAM_CCH];

    if (pt->nTwin == TWIN_SAME || !HasSameName(pi, piFirst))
        return;
    Str_Copy(s_szArgs, ARRAYSIZE(s_szArgs), ArgsOf(piFirst));
    pt->nTwin = IsSameStart(pi, pt, ptFirst->pszProgram, s_szArgs, piFirst->pszFolder) ||
        (pi->pszCopy != NULL && piFirst->pszCopy != NULL && IsSameFile(pi->pszCopy, piFirst->pszCopy)) ?
        TWIN_SAME : TWIN_NAME;
}

void GroupIn_FindTwins(const GROUPREC *pg, TAKEITEM *pTake, const PMGROUP *pgThere)
{
    SHORTCUTDATA *pData = pgThere != NULL ? Mem_Alloc(sizeof(*pData)) : NULL;
    WCHAR szLabel[LABEL_CCH];
    UINT i, j;

    for (i = 0; i < pg->cItems; i++)
    {
        const GROUPITEM *pi = &pg->pItems[i];
        TAKEITEM *pt = &pTake[i];

        pt->nTwin = TWIN_NONE;
        GetFileLabel(pi, szLabel);
        for (j = 0; pData != NULL && pt->nTwin != TWIN_SAME && j < pgThere->cItems; j++)
        {
            const WCHAR *pszPath = pgThere->pItems[j].pszPath;

            if (lstrcmpiW(pgThere->pItems[j].pszName, szLabel) != 0)
                continue;
            pt->nTwin = (pi->pszCopy != NULL && IsSameFile(pi->pszCopy, pszPath)) ||
                (Shortcut_Read(pszPath, pData) && IsSameStart(pi, pt, pData->szProgram, pData->szArgs, pData->szFolder)) ?
                TWIN_SAME : TWIN_NAME;
        }
        for (j = 0; j < i; j++)
            GroupIn_CompareTwo(&pg->pItems[j], &pTake[j], pi, pt);
    }
    Mem_Free(pData);
}

/* In the folder, or in that of all users: of two with the same name only one would be shown. */
static BOOL IsFileTaken(const PMGROUP *pgThere, const WCHAR *pszFile)
{
    UINT i;

    if (PathFileExistsW(pszFile))
        return TRUE;
    for (i = 0; pgThere != NULL && i < pgThere->cItems; i++)
        if (lstrcmpiW(PathFindFileNameW(pgThere->pItems[i].pszPath), PathFindFileNameW(pszFile)) == 0)
            return TRUE;
    return FALSE;
}

/* "Notepad.lnk" in the folder, or "Notepad (2).lnk" if there is one. */
static BOOL GetLinkFile(const WCHAR *pszFolder, const PMGROUP *pgThere, const GROUPITEM *pi, const WCHAR *pszExt,
    WCHAR *pszOut)
{
    WCHAR szName[LABEL_CCH], szFull[2 * MAX_PATH];
    UINT n;

    GetFileLabel(pi, szName);

    for (n = 1; n <= NAMES_MOST; n++)
    {
        int cch = n == 1 ? wnsprintfW(szFull, ARRAYSIZE(szFull), L"%s\\%s%s", pszFolder, szName, pszExt) :
            wnsprintfW(szFull, ARRAYSIZE(szFull), L"%s\\%s (%u)%s", pszFolder, szName, n, pszExt);

        if (cch <= 0 || cch >= MAX_PATH)
            return FALSE;
        if (!IsFileTaken(pgThere, szFull))
        {
            Str_Copy(pszOut, MAX_PATH, szFull);
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL MakeItem(const GROUPITEM *pi, const TAKEITEM *pt, const WCHAR *pszFolder, const PMGROUP *pgThere, PMITEM *pOut)
{
    WCHAR szFile[MAX_PATH];
    NEWSHORTCUT ns;

    /* One whose key is taken is made anew, without it. */
    if (pi->pszCopy != NULL && (!pi->fKeyTaken || pi->pszCommand[0] == L'\0'))
    {
        if (!GetLinkFile(pszFolder, pgThere, pi, PathFindExtensionW(pi->pszCopy), szFile) ||
            !CopyFileW(pi->pszCopy, szFile, TRUE))
            return FALSE;
        pOut->pszPath = Str_Dup(szFile);
        return pOut->pszPath != NULL;
    }

    /* A shortcut has room for so much, and one that is cut short leads to another place. */
    if (pt->pszProgram == NULL || lstrlenW(pt->pszProgram) >= MAX_PATH || lstrlenW(pi->pszFolder) >= MAX_PATH ||
        lstrlenW(pi->pszIconFile) >= MAX_PATH || !GetLinkFile(pszFolder, pgThere, pi, L".lnk", szFile))
        return FALSE;

    ZeroMemory(&ns, sizeof(ns));
    ns.pszProgram = pt->pszProgram;
    ns.pszArgs = ArgsOf(pi);
    ns.pszFolder = pi->pszFolder;
    ns.wKey = pi->wKey;
    ns.fMinimized = pi->fMinimized;
    ns.pszIconFile = pi->pszIconFile;
    ns.iIcon = pi->iIcon;
    if (!Shortcut_CreateFrom(szFile, &ns))
        return FALSE;
    pOut->pszPath = Str_Dup(szFile);
    return pOut->pszPath != NULL;
}

/* Makes them in this folder. pMade has room for all, and gets the paths of those that are there then. */
static UINT MakeItems(const GROUPREC *pg, const TAKEITEM *pTake, const WCHAR *pszFolder, const PMGROUP *pgThere,
    PMITEM *pMade, UINT *pcFailed)
{
    UINT i, c = 0, uErrorMode = SetErrorMode(SEM_FAILCRITICALERRORS);

    SetErrorMode(uErrorMode | SEM_FAILCRITICALERRORS);
    for (i = 0; i < pg->cItems; i++)
    {
        if (!pTake[i].fTake)
            continue;
        if (MakeItem(&pg->pItems[i], &pTake[i], pszFolder, pgThere, &pMade[c]))
            c++;
        else
            (*pcFailed)++;
    }
    SetErrorMode(uErrorMode);
    return c;
}

static void FreeMade(PMITEM *pMade, UINT c)
{
    UINT i;

    for (i = 0; pMade != NULL && i < c; i++)
        Mem_Free(pMade[i].pszPath);
    Mem_Free(pMade);
}

BOOL GroupIn_Make(const GROUPREC *pg, const TAKEITEM *pTake, const WCHAR *pszName, UINT *pcMade, UINT *pcFailed)
{
    WCHAR szFolder[MAX_PATH];
    PMITEM *pMade = Mem_Alloc((pg->cItems + 1) * sizeof(*pMade));
    PMGROUP group;
    BOOL fDone;

    *pcMade = *pcFailed = 0;
    /* Once more: the wizard may have been open for a while. */
    fDone = pMade != NULL && !IsTaken(pszName) && !IsSpecial(pszName) && StartMenu_CreateGroupFolder(pszName) &&
        StartMenu_FindFolder(pszName, FALSE, szFolder, ARRAYSIZE(szFolder));
    if (fDone)
        *pcMade = MakeItems(pg, pTake, szFolder, NULL, pMade, pcFailed);

    /* The folder is ours. If anything is in it all the same, Windows does not take it away. */
    if (fDone && *pcMade == 0 && *pcFailed > 0)
    {
        RemoveDirectoryW(szFolder);
        fDone = FALSE;
    }
    if (fDone && *pcMade > 0)
    {
        ZeroMemory(&group, sizeof(group));
        group.pszRel = (WCHAR *)pszName;
        ItemOrder_Set(&group, ITEMS_BYHAND);
        Settings_SaveItemPlaces(pszName, pMade, *pcMade);
    }
    FreeMade(pMade, *pcMade);
    return fDone;
}

PMGROUP *GroupIn_FindHere(const WCHAR *pszTitle)
{
    WCHAR szName[GROUPNAME_CCH - 8];
    PMGROUP *pg;

    Str_Copy(szName, ARRAYSIZE(szName) - 16, pszTitle);
    StrTrimW(szName, L" \t");
    if (szName[0] == L'\0')
        return NULL;
    SafeName_Make(szName, ARRAYSIZE(szName));
    if (IsSpecial(szName))
        return NULL;
    pg = Model_FindAny(szName);
    return pg != NULL && !pg->fDesktop && !pg->fApps && !pg->fResults ? pg : NULL;
}

BOOL GroupIn_AddTo(const GROUPREC *pg, const TAKEITEM *pTake, PMGROUP *pgThere, UINT *pcMade, UINT *pcFailed)
{
    WCHAR szFolder[MAX_PATH];
    PMITEM *pAll = Mem_Alloc((pgThere->cItems + pg->cItems + 1) * sizeof(*pAll));
    PMITEM *pMade = Mem_Alloc((pg->cItems + 1) * sizeof(*pMade));
    BOOL fDone = pAll != NULL && pMade != NULL && StartMenu_GetUserFolder(pgThere, szFolder, ARRAYSIZE(szFolder));

    *pcMade = *pcFailed = 0;
    if (fDone)
        *pcMade = MakeItems(pg, pTake, szFolder, pgThere, pMade, pcFailed);

    /* These pointers are only lent: the paths belong to the model, and to pMade. */
    if (fDone && *pcMade > 0 && ItemOrder_Get(pgThere) == ITEMS_BYHAND)
    {
        ItemOrder_Sort(pgThere);
        CopyMemory(pAll, pgThere->pItems, pgThere->cItems * sizeof(*pAll));
        CopyMemory(pAll + pgThere->cItems, pMade, *pcMade * sizeof(*pAll));
        Settings_SaveItemPlaces(pgThere->pszRel, pAll, pgThere->cItems + *pcMade);
    }
    Mem_Free(pAll);
    FreeMade(pMade, *pcMade);
    return fDone;
}
