/*
 * GROUPOPS.C
 *   The commands of the File menu that act on a whole group.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "groupops.h"
#include "dialogs.h"
#include "settings.h"
#include "startmenu.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"

/* Leaves room in a path for the folder it is in. */
#define NAME_CCH    (MAX_PATH / 2)

BOOL Groups_IsMeant(void)
{
    const PMGROUP *pg = Workspace_GetActive();

    return pg != NULL && !pg->fResults && (pg->cItems == 0 || (pg->hwnd != NULL && IsIconic(pg->hwnd)));
}

/* The current group, if it is one that may be changed; if not, says why. */
static PMGROUP *GetChangeable(HWND hwndOwner)
{
    PMGROUP *pg = Workspace_GetActive();

    if (pg == NULL || pg->fResults)
    {
        Msg_Show(hwndOwner, IDS_NOGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return NULL;
    }

    if (pg->fApps)
    {
        Msg_Show(hwndOwner, IDS_APPSFIXED, pg->pszName, NULL, MB_OK | MB_ICONINFORMATION);
        return NULL;
    }

    if (StartMenu_IsFixed(pg->pszRel))
    {
        Msg_Show(hwndOwner, IDS_GROUPFIXED, pg->pszName, NULL, MB_OK | MB_ICONINFORMATION);
        return NULL;
    }

    return pg;
}

/* TRUE if another folder has the name already. A change of capitals only is no other folder. */
static BOOL IsTaken(const WCHAR *pszRel, const WCHAR *pszNewRel)
{
    WCHAR szFolder[MAX_PATH];

    return lstrcmpiW(pszRel, pszNewRel) != 0 &&
        (StartMenu_FindFolder(pszNewRel, FALSE, szFolder, ARRAYSIZE(szFolder)) ||
         StartMenu_FindFolder(pszNewRel, TRUE, szFolder, ARRAYSIZE(szFolder)));
}

void Groups_New(HWND hwndOwner)
{
    WCHAR szName[NAME_CCH] = L"";

    if (!Dlg_NameGroup(hwndOwner, IDS_NEWGROUPTITLE, szName, NAME_CCH))
        return;

    /* The folder may be there and be no group, because it only holds others. */
    if (Model_FindGroup(&g_model, szName) != NULL || IsTaken(L"", szName))
    {
        Msg_Show(hwndOwner, IDS_GROUPEXISTS, szName, NULL, MB_OK | MB_ICONWARNING);
        return;
    }

    if (!StartMenu_CreateGroupFolder(szName))
    {
        Msg_Show(hwndOwner, IDS_CREATEFAIL, szName, NULL, MB_OK | MB_ICONERROR);
        return;
    }

    /* The Start Menu is read again, and the new group comes up open. */
    Workspace_Reload(szName, TRUE);
}

/* ---- Another name ---- */

/* The shared folder first: if Windows does not allow that, nothing has changed yet. */
static BOOL RenameFolders(HWND hwndOwner, const WCHAR *pszRel, const WCHAR *pszNewRel)
{
    WCHAR szFrom[MAX_PATH];
    WCHAR szTo[MAX_PATH];
    int fCommon;

    for (fCommon = 1; fCommon >= 0; fCommon--)
    {
        if (!StartMenu_FindFolder(pszRel, fCommon, szFrom, ARRAYSIZE(szFrom)))
            continue;

        Str_Copy(szTo, ARRAYSIZE(szTo), szFrom);
        PathRemoveFileSpecW(szTo);
        Path_Join(szTo, ARRAYSIZE(szTo), szTo, PathFindFileNameW(pszNewRel));

        if (!g_sysint.FileOperation(hwndOwner, FILEOP_RENAME, szFrom, szTo))
            return FALSE;
    }

    return TRUE;
}

/* The group and those inside it, all still under their old names in the model. */
static void KeepVisits(const WCHAR *pszRel, const WCHAR *pszNewRel)
{
    WCHAR szNew[MAX_PATH];
    int cch = lstrlenW(pszRel);
    UINT i;

    for (i = 0; i < g_model.cGroups; i++)
    {
        const WCHAR *pszOld = g_model.ppGroups[i]->pszRel;

        if (StrCmpNIW(pszOld, pszRel, cch) != 0 || (pszOld[cch] != L'\0' && pszOld[cch] != L'\\'))
            continue;

        Str_Copy(szNew, ARRAYSIZE(szNew), pszNewRel);
        Str_Cat(szNew, ARRAYSIZE(szNew), pszOld + cch);
        Settings_RenameGroup(pszOld, szNew);
    }
}

void Groups_Rename(HWND hwndOwner)
{
    WCHAR szName[NAME_CCH];
    WCHAR szOldName[NAME_CCH];
    WCHAR szRel[MAX_PATH];
    WCHAR szNewRel[MAX_PATH];
    PMGROUP *pg = GetChangeable(hwndOwner);
    BOOL fOpen;

    if (pg == NULL)
        return;

    if (StartMenu_IsNamedByWindows(pg->pszRel))
    {
        Msg_Show(hwndOwner, IDS_GROUPNAMED, pg->pszName, NULL, MB_OK | MB_ICONINFORMATION);
        return;
    }

    fOpen = !IsIconic(pg->hwnd);
    Str_Copy(szRel, ARRAYSIZE(szRel), pg->pszRel);
    Str_Copy(szOldName, ARRAYSIZE(szOldName), PathFindFileNameW(szRel));
    Str_Copy(szName, ARRAYSIZE(szName), szOldName);

    if (!Dlg_NameGroup(hwndOwner, IDS_GROUPPROPSTITLE, szName, ARRAYSIZE(szName)))
        return;

    /* As it was shown: a very long one is cut short in the dialog, and loses a space at its end. */
    StrTrimW(szOldName, L" \t");
    if (lstrcmpW(szName, szOldName) == 0)
        return;

    Str_Copy(szNewRel, ARRAYSIZE(szNewRel), szRel);
    if (!PathRemoveFileSpecW(szNewRel))
        szNewRel[0] = L'\0';
    Path_Join(szNewRel, ARRAYSIZE(szNewRel), szNewRel, szName);

    if (IsTaken(szRel, szNewRel))
    {
        Msg_Show(hwndOwner, IDS_GROUPEXISTS, szName, NULL, MB_OK | MB_ICONWARNING);
        return;
    }

    if (!RenameFolders(hwndOwner, szRel, szNewRel))
    {
        Msg_Show(hwndOwner, IDS_GROUPFAIL, pg->pszName, NULL, MB_OK | MB_ICONERROR);
        Workspace_Reload(NULL, FALSE);
        return;
    }

    KeepVisits(szRel, szNewRel);
    Workspace_Reload(szNewRel, fOpen);
}

/* ---- Deleting ---- */

void Groups_Delete(HWND hwndOwner)
{
    WCHAR szFolder[2][MAX_PATH];
    WCHAR szNextRel[MAX_PATH];
    PMGROUP *pg = GetChangeable(hwndOwner);
    WCHAR szInside[2 * MAX_PATH];
    BOOL fShared, fDone = TRUE;
    int iGroup, fCommon;

    if (pg == NULL)
        return;

    /* The disk is asked, not the model: an installer may have been there since. */
    if (StartMenu_FindInside(pg, szInside, ARRAYSIZE(szInside)))
    {
        Msg_Show(hwndOwner, IDS_GROUPHOLDS, pg->pszName, szInside, MB_OK | MB_ICONINFORMATION);
        return;
    }

    for (fCommon = 0; fCommon < 2; fCommon++)
    {
        if (!StartMenu_FindFolder(pg->pszRel, fCommon, szFolder[fCommon], MAX_PATH))
            szFolder[fCommon][0] = L'\0';
    }

    fShared = szFolder[TRUE][0] != L'\0';
    if (Msg_Show(hwndOwner, fShared ? IDS_DELETESHARED : IDS_DELETEGROUP, pg->pszName, NULL,
        MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) != IDOK)
        return;

    /* Once more: the question may have been open for a while. */
    if (StartMenu_FindInside(pg, szInside, ARRAYSIZE(szInside)))
    {
        Msg_Show(hwndOwner, IDS_GROUPHOLDS, pg->pszName, szInside, MB_OK | MB_ICONINFORMATION);
        return;
    }

    /* The user goes on from the group beside it. Main is always there and always first. */
    iGroup = Model_IndexOfGroup(&g_model, pg);
    iGroup = (UINT)iGroup + 1 < g_model.cGroups ? iGroup + 1 : iGroup - 1;
    Str_Copy(szNextRel, ARRAYSIZE(szNextRel), g_model.ppGroups[iGroup]->pszRel);

    /* The shared one first here too. */
    for (fCommon = 1; fDone && fCommon >= 0; fCommon--)
    {
        if (szFolder[fCommon][0] != L'\0')
            fDone = g_sysint.FileOperation(hwndOwner, FILEOP_DELETE, szFolder[fCommon], NULL);
    }

    if (fDone)
        Settings_SetVisits(pg->pszRel, 0);

    Workspace_Reload(fDone ? szNextRel : NULL, FALSE);
}
