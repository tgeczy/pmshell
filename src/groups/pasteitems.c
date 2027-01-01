/*
 * PASTEITEMS.C
 *   Files become program items.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "pasteitems.h"
#include "itemops.h"
#include "search.h"
#include "shortcut.h"
#include "sysint.h"
#include "twins.h"
#include "util.h"
#include "workspace.h"

#define TRIES       10      /* another program may have the clipboard open for a moment */
#define TRY_MS      20
#define NAMES_MOST  999

/* ---- What has been copied ---- */

WCHAR *PasteItems_ReadDrop(HDROP hDrop)
{
    UINT cFiles = DragQueryFileW(hDrop, 0xFFFFFFFF, NULL, 0);
    UINT cch = 1;
    WCHAR *pszAll;
    UINT i;

    for (i = 0; i < cFiles; i++)
        cch += DragQueryFileW(hDrop, i, NULL, 0) + 1;

    pszAll = cFiles > 0 ? Mem_Alloc(cch * sizeof(WCHAR)) : NULL;
    for (i = 0, cch = 0; pszAll != NULL && i < cFiles; i++)
        cch += DragQueryFileW(hDrop, i, pszAll + cch, DragQueryFileW(hDrop, i, NULL, 0) + 1) + 1;
    return pszAll;
}

WCHAR *PasteItems_ReadClipboard(HWND hwnd)
{
    WCHAR *pszAll = NULL;
    HANDLE hDrop;
    int i;

    if (!IsClipboardFormatAvailable(CF_HDROP))
        return NULL;

    for (i = 0; !OpenClipboard(hwnd); i++)
    {
        if (i == TRIES)
            return NULL;
        Sleep(TRY_MS);
    }

    hDrop = GetClipboardData(CF_HDROP);
    if (hDrop != NULL)
        pszAll = PasteItems_ReadDrop((HDROP)hDrop);
    CloseClipboard();
    return pszAll;
}

/* ---- Making the items ---- */

/* A shortcut, which is copied as it is: one to a shortcut would be of no use. */
static BOOL IsShortcut(const WCHAR *pszFile)
{
    const WCHAR *pszExt = PathFindExtensionW(pszFile);

    return lstrcmpiW(pszExt, L".lnk") == 0 || lstrcmpiW(pszExt, L".url") == 0 || lstrcmpiW(pszExt, L".pif") == 0;
}

/* The full name of the new item's file, one that is free: "Letter.lnk", or "Letter (2).lnk". */
static BOOL GetFreeName(const WCHAR *pszFolder, const WCHAR *pszFile, WCHAR *pszOut)
{
    const WCHAR *pszExt = IsShortcut(pszFile) ? PathFindExtensionW(pszFile) : L".lnk";
    WCHAR szName[MAX_PATH];
    WCHAR szFull[2 * MAX_PATH];
    UINT n;

    Str_Copy(szName, ARRAYSIZE(szName), PathFindFileNameW(pszFile));
    if (PathIsRootW(pszFile))
        szName[1] = L'\0';      /* a drive: its letter */
    else if (!PathIsDirectoryW(pszFile))
        PathRemoveExtensionW(szName);

    for (n = 1; n <= NAMES_MOST; n++)
    {
        int cch = n == 1 ?
            wnsprintfW(szFull, ARRAYSIZE(szFull), L"%s\\%s%s", pszFolder, szName, pszExt) :
            wnsprintfW(szFull, ARRAYSIZE(szFull), L"%s\\%s (%u)%s", pszFolder, szName, n, pszExt);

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

/* TRUE if a group has an item for the file, or for what the shortcut starts. */
static BOOL HasTwin(const TWINS *pTwins, const WCHAR *pszFile, TWIN *pOut)
{
    WCHAR szProgram[MAX_PATH];
    WCHAR szArgs[MAX_PATH];

    if (!IsShortcut(pszFile))
        return Twins_FindProgram(pTwins, pszFile, L"", pOut);
    return Shortcut_GetProgram(pszFile, szProgram, ARRAYSIZE(szProgram), szArgs, ARRAYSIZE(szArgs)) &&
        Twins_FindProgram(pTwins, szProgram, szArgs, pOut);
}

/*
 * Some are there already: says where the first of them is, and asks. FALSE if
 * nothing is to be made; else pfTwins says whether those are to be made too.
 */
static BOOL AskAboutTwins(HWND hwndOwner, const TWINS *pTwins, const WCHAR *pszFiles, BOOL *pfTwins)
{
    WCHAR szCount[16];
    TWIN twin, first;
    UINT cTwins = 0, cFiles = 0;
    const WCHAR *psz;
    int nAnswer;

    *pfTwins = TRUE;
    for (psz = pszFiles; *psz != L'\0'; psz += lstrlenW(psz) + 1)
    {
        cFiles++;
        if (HasTwin(pTwins, psz, &twin) && cTwins++ == 0)
            first = twin;
    }
    if (cTwins == 0)
        return TRUE;

    if (cFiles == 1)
        return Msg_Show(hwndOwner, IDS_TWIN, first.szItem, first.szGroup, MB_OKCANCEL | MB_ICONQUESTION) == IDOK;

    wnsprintfW(szCount, ARRAYSIZE(szCount), L"%u", cTwins);
    nAnswer = Msg_ShowThree(hwndOwner, IDS_TWINS, szCount, first.szItem, first.szGroup, MB_YESNOCANCEL | MB_ICONQUESTION);
    *pfTwins = nAnswer == IDYES;
    return nAnswer == IDYES || nAnswer == IDNO;
}

static BOOL MakeItem(const WCHAR *pszFolder, const WCHAR *pszFile, WCHAR *pszNew)
{
    WCHAR szCommand[MAX_PATH + 3];

    if (lstrlenW(pszFile) >= MAX_PATH || !PathFileExistsW(pszFile) || !GetFreeName(pszFolder, pszFile, pszNew))
        return FALSE;
    if (IsShortcut(pszFile))
        return CopyFileW(pszFile, pszNew, TRUE);

    wnsprintfW(szCommand, ARRAYSIZE(szCommand), L"\"%s\"", pszFile);
    return Shortcut_Create(pszNew, szCommand);
}

static void Add(HWND hwndOwner, PMGROUP *pg, const WCHAR *pszFiles)
{
    WCHAR szFolder[MAX_PATH], szNew[MAX_PATH], szFirst[MAX_PATH] = L"";
    WCHAR szText[128];
    UINT cMade = 0, cFailed = 0;
    TWINS *pTwins;
    TWIN twin;
    BOOL fTwins;
    const WCHAR *psz;

    if (pg == NULL || pg->fResults)
    {
        Msg_Show(hwndOwner, IDS_NOGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (pg->fApps)
    {
        Msg_Show(hwndOwner, IDS_APPSFIXED, pg->pszName, NULL, MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!Items_GetFolderFor(pg, szFolder, ARRAYSIZE(szFolder)))
    {
        Msg_Show(hwndOwner, IDS_CREATEFAIL, pg->pszName, NULL, MB_OK | MB_ICONERROR);
        return;
    }

    pTwins = Twins_Read();
    if (AskAboutTwins(hwndOwner, pTwins, pszFiles, &fTwins))
    {
        for (psz = pszFiles; *psz != L'\0'; psz += lstrlenW(psz) + 1)
        {
            if (!fTwins && HasTwin(pTwins, psz, &twin))
                continue;
            if (!MakeItem(szFolder, psz, szNew))
            {
                cFailed++;
                continue;
            }
            if (cMade++ == 0)
                Str_Copy(szFirst, ARRAYSIZE(szFirst), szNew);
        }
    }
    Twins_Free(pTwins);

    if (cMade > 0)
    {
        Items_GroupChanged(pg);
        Search_Update();
        Workspace_OpenGroup(pg, Model_FindItemByPath(pg, szFirst));
        if (cMade > 1)
        {
            wnsprintfW(szText, ARRAYSIZE(szText), Str_Load(IDS_PASTED), cMade);
            Search_Tell(szText);
        }
    }
    if (cFailed > 0)
    {
        wnsprintfW(szText, ARRAYSIZE(szText), L"%u", cFailed);
        Msg_Show(hwndOwner, IDS_PASTEFAIL, szText, NULL, MB_OK | MB_ICONERROR);
    }
}

void PasteItems_Paste(HWND hwndOwner)
{
    WCHAR *pszFiles = g_sysint.GetCopiedFiles(hwndOwner);

    if (pszFiles == NULL)
        Msg_Show(hwndOwner, IDS_NOTHINGCOPIED, NULL, NULL, MB_OK | MB_ICONINFORMATION);
    else
        Add(hwndOwner, Workspace_GetActive(), pszFiles);
    Mem_Free(pszFiles);
}

void PasteItems_Drop(HWND hwndOwner, PMGROUP *pg, HDROP hDrop)
{
    WCHAR *pszFiles = PasteItems_ReadDrop(hDrop);

    DragFinish(hDrop);
    if (pszFiles != NULL)
        Add(hwndOwner, pg, pszFiles);
    Mem_Free(pszFiles);
}
