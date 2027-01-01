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
#include "twins.h"
#include "util.h"

#define PROGRAM_CCH     1024
#define NAMES_MOST      999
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

void GroupIn_CheckKeys(GROUPREC *pg)
{
    TWIN twin;
    UINT i;

    for (i = 0; i < pg->cItems; i++)
    {
        GROUPITEM *pi = &pg->pItems[i];

        if (pi->wKey != 0 && Twins_FindKey(pi->wKey, &twin))
        {
            pi->wKey = 0;
            pi->fKeyTaken = TRUE;
        }
    }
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

BOOL GroupIn_FindBare(const GROUPITEM *pi, WCHAR *pszOut)
{
    WCHAR *pszProgram = Mem_Alloc(PROGRAM_CCH * sizeof(WCHAR));
    BOOL fFound = FALSE;

    if (pszProgram != NULL)
    {
        GroupRec_SplitCommand(pi->pszCommand, pszProgram, PROGRAM_CCH);
        if (pszProgram[0] != L'\0' && lstrlenW(pszProgram) < MAX_PATH && IsBare(pszProgram))
        {
            Shortcut_FindProgram(pszProgram, pszOut, MAX_PATH);
            fFound = !PathIsRelativeW(pszOut);
        }
    }
    Mem_Free(pszProgram);
    return fFound;
}

int GroupIn_StateOf(const GROUPITEM *pi)
{
    WCHAR szFull[PROGRAM_CCH];
    WCHAR *pszProgram = Mem_Alloc(PROGRAM_CCH * sizeof(WCHAR));
    DWORD dwAttributes;
    UINT uErrorMode;
    int nState = ITEM_MISSING;

    if (pszProgram == NULL)
        return nState;
    GroupRec_SplitCommand(pi->pszCommand, pszProgram, PROGRAM_CCH);
    if (!Path_Expand(pszProgram, szFull, ARRAYSIZE(szFull)))
        szFull[0] = L'\0';

    if (IsRemote(szFull) || IsRemote(pi->pszFolder) || IsRemote(pi->pszIconFile))
        nState = ITEM_REMOTE;
    else if (szFull[0] != L'\0' && IsBare(pszProgram))
        nState = GroupIn_FindBare(pi, szFull) ? ITEM_FOUND : ITEM_BARE;
    else if (szFull[0] != L'\0' && !PathIsRelativeW(szFull))
    {
        /* A drive with nothing in it would bring up a question of Windows. */
        uErrorMode = SetErrorMode(SEM_FAILCRITICALERRORS);
        SetErrorMode(uErrorMode | SEM_FAILCRITICALERRORS);
        dwAttributes = GetFileAttributesW(szFull);
        SetErrorMode(uErrorMode);
        if (dwAttributes != INVALID_FILE_ATTRIBUTES && !(dwAttributes & FILE_ATTRIBUTE_DIRECTORY))
            nState = ITEM_READY;
    }
    Mem_Free(pszProgram);
    return nState;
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

/* "Notepad.lnk" in the folder, or "Notepad (2).lnk" if there is one. */
static BOOL GetLinkFile(const WCHAR *pszFolder, const WCHAR *pszLabel, WCHAR *pszOut)
{
    WCHAR szName[128], szFull[2 * MAX_PATH];
    UINT n;

    Str_Copy(szName, ARRAYSIZE(szName), pszLabel);
    StrTrimW(szName, L" \t");
    if (szName[0] == L'\0')
        Str_Copy(szName, ARRAYSIZE(szName), Str_Load(IDS_IMPORT_NONAME));
    SafeName_Make(szName, ARRAYSIZE(szName));

    for (n = 1; n <= NAMES_MOST; n++)
    {
        int cch = n == 1 ? wnsprintfW(szFull, ARRAYSIZE(szFull), L"%s\\%s.lnk", pszFolder, szName) :
            wnsprintfW(szFull, ARRAYSIZE(szFull), L"%s\\%s (%u).lnk", pszFolder, szName, n);

        if (cch <= 0 || cch >= MAX_PATH)
            return FALSE;
        if (!PathFileExistsW(szFull))
        {
            Str_Copy(pszOut, MAX_PATH, szFull);
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL MakeItem(const GROUPITEM *pi, const WCHAR *pszFolder, PMITEM *pOut)
{
    WCHAR szFile[MAX_PATH], szFound[MAX_PATH];
    WCHAR *pszProgram = Mem_Alloc(PROGRAM_CCH * sizeof(WCHAR));
    NEWSHORTCUT ns;
    BOOL fDone = FALSE;

    ZeroMemory(&ns, sizeof(ns));
    if (pszProgram != NULL && GetLinkFile(pszFolder, pi->pszLabel, szFile))
    {
        ns.pszArgs = GroupRec_SplitCommand(pi->pszCommand, pszProgram, PROGRAM_CCH);
        while (*ns.pszArgs == L' ')
            ns.pszArgs++;
        ns.pszProgram = GroupIn_FindBare(pi, szFound) ? szFound : pszProgram;     /* as it was shown */

        /* A shortcut has room for so much, and one that is cut short leads to another place. */
        if (lstrlenW(pszProgram) < MAX_PATH && lstrlenW(pi->pszFolder) < MAX_PATH && lstrlenW(pi->pszIconFile) < MAX_PATH)
            fDone = TRUE;

        /* Windows would make "Desktop\\OLD.EXE" of a name that it does not know. */
        if (ns.pszProgram == pszProgram && IsBare(pszProgram))
            fDone = FALSE;
        ns.pszFolder = pi->pszFolder;
        ns.wKey = pi->wKey;
        ns.fMinimized = pi->fMinimized;
        ns.pszIconFile = pi->pszIconFile;
        ns.iIcon = pi->iIcon;
        fDone = fDone && Shortcut_CreateFrom(szFile, &ns);
        if (fDone)
            fDone = (pOut->pszPath = Str_Dup(szFile)) != NULL;
    }
    Mem_Free(pszProgram);
    return fDone;
}

BOOL GroupIn_Make(const GROUPREC *pg, const BOOL *pfTake, const WCHAR *pszName, UINT *pcFailed)
{
    WCHAR szFolder[MAX_PATH];
    PMITEM *pItems = Mem_Alloc((pg->cItems + 1) * sizeof(*pItems));
    PMGROUP group;
    UINT i, c = 0, uErrorMode = SetErrorMode(SEM_FAILCRITICALERRORS);
    BOOL fDone;

    SetErrorMode(uErrorMode | SEM_FAILCRITICALERRORS);
    *pcFailed = 0;
    /* Once more: the preview may have been open for a while. */
    fDone = pItems != NULL && !IsTaken(pszName) && !IsSpecial(pszName) && StartMenu_CreateGroupFolder(pszName) &&
        StartMenu_FindFolder(pszName, FALSE, szFolder, ARRAYSIZE(szFolder));

    for (i = 0; fDone && i < pg->cItems; i++)
    {
        if (!pfTake[i])
            continue;
        if (MakeItem(&pg->pItems[i], szFolder, &pItems[c]))
            c++;
        else
            (*pcFailed)++;
    }

    /* The folder is ours, and so is all that is in it. */
    if (fDone && c == 0 && *pcFailed > 0)
    {
        RemoveDirectoryW(szFolder);
        fDone = FALSE;
    }
    if (fDone && c > 0)
    {
        ZeroMemory(&group, sizeof(group));
        group.pszRel = (WCHAR *)pszName;
        ItemOrder_Set(&group, ITEMS_BYHAND);
        Settings_SaveItemPlaces(pszName, pItems, c);
    }
    for (i = 0; pItems != NULL && i < c; i++)
        Mem_Free(pItems[i].pszPath);
    Mem_Free(pItems);
    SetErrorMode(uErrorMode);
    return fDone;
}
