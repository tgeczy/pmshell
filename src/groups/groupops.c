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
#include "grouporder.h"
#include "itemorder.h"
#include "numberkeys.h"
#include "photoicon.h"
#include "settings.h"
#include "startmenu.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"
#include "workspaces.h"

/* Leaves room in a path for the folder it is in. */
#define NAME_CCH    (MAX_PATH / 2)

BOOL Groups_IsMeant(void)
{
    const PMGROUP *pg = Workspace_GetActive();

    return pg != NULL && !pg->fResults && (pg->cItems == 0 || (pg->hwnd != NULL && IsIconic(pg->hwnd)));
}

/* TRUE if the group may be changed; if not, says why. */
static BOOL IsChangeable(HWND hwndOwner, const PMGROUP *pg)
{
    if (pg == NULL || pg->fResults)
    {
        Msg_Show(hwndOwner, IDS_NOGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return FALSE;
    }

    if (pg->fApps)
    {
        Msg_Show(hwndOwner, IDS_APPSFIXED, pg->pszName, NULL, MB_OK | MB_ICONINFORMATION);
        return FALSE;
    }

    if (pg->fDesktop || StartMenu_IsFixed(pg->pszRel))
    {
        Msg_Show(hwndOwner, IDS_GROUPFIXED, pg->pszName, NULL, MB_OK | MB_ICONINFORMATION);
        return FALSE;
    }

    return TRUE;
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

    if (!Dlg_AskName(hwndOwner, IDS_NEWGROUPTITLE, 0, szName, NAME_CCH))
        return;

    /* It is there, and the workspace does not show it: it comes in. */
    if (Model_FindGroup(&g_away, szName) != NULL)
    {
        Workspaces_PutIn(szName);
        Workspace_Reload(szName, TRUE);
        Workspace_KeepOne();
        return;
    }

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
    Workspaces_PutIn(szName);
    Workspace_Reload(szName, TRUE);
    Workspace_KeepOne();
}

/* ---- Another name ---- */

/* The items in this folder and below it have another path: their number keys go with them, and how often they were opened. */
static void MoveItemsOf(const WCHAR *pszFrom, const WCHAR *pszTo)
{
    WCHAR szNew[MAX_PATH];
    int cch = lstrlenW(pszFrom);
    UINT i, j;

    for (i = 0; i < Model_CountAll(); i++)
    {
        const PMGROUP *pg = Model_GetAny(i);

        for (j = 0; j < pg->cItems; j++)
        {
            const WCHAR *pszPath = pg->pItems[j].pszPath;

            if (pg->pItems[j].fPlace || StrCmpNIW(pszPath, pszFrom, cch) != 0 || pszPath[cch] != L'\\')
                continue;
            Str_Copy(szNew, ARRAYSIZE(szNew), pszTo);
            Str_Cat(szNew, ARRAYSIZE(szNew), pszPath + cch);
            NumberKeys_OnMoved(pszPath, szNew);
            ItemOrder_MoveOpened(pszPath, szNew);
        }
    }
}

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
        MoveItemsOf(szFrom, szTo);
    }

    return TRUE;
}

/*
 * The group and those inside it take the new name in the settings and in the
 * model, so that each of them is found again and comes back as it stood.
 */
static void MoveGroups(const WCHAR *pszRel, const WCHAR *pszNewRel)
{
    WCHAR szNew[MAX_PATH];
    int cch = lstrlenW(pszRel);
    UINT i;

    for (i = 0; i < Model_CountAll(); i++)
    {
        PMGROUP *pg = Model_GetAny(i);
        const WCHAR *pszOld = pg->pszRel;

        if (StrCmpNIW(pszOld, pszRel, cch) != 0 || (pszOld[cch] != L'\0' && pszOld[cch] != L'\\'))
            continue;

        Str_Copy(szNew, ARRAYSIZE(szNew), pszNewRel);
        Str_Cat(szNew, ARRAYSIZE(szNew), pszOld + cch);
        Settings_RenameGroup(pszOld, szNew);
        Model_SetGroupFolder(pg, szNew);
    }
}

PMGROUP *Groups_Rename(HWND hwndOwner, PMGROUP *pg)
{
    WCHAR szName[NAME_CCH];
    WCHAR szOldName[NAME_CCH];
    WCHAR szRel[MAX_PATH];
    WCHAR szNewRel[MAX_PATH];

    if (!IsChangeable(hwndOwner, pg))
        return NULL;

    if (StartMenu_IsNamedByWindows(pg->pszRel))
    {
        Msg_Show(hwndOwner, IDS_GROUPNAMED, pg->pszName, NULL, MB_OK | MB_ICONINFORMATION);
        return NULL;
    }

    Str_Copy(szRel, ARRAYSIZE(szRel), pg->pszRel);
    Str_Copy(szOldName, ARRAYSIZE(szOldName), PathFindFileNameW(szRel));
    Str_Copy(szName, ARRAYSIZE(szName), szOldName);

    if (!Dlg_AskName(hwndOwner, IDS_RENAMEGROUPTITLE, 0, szName, ARRAYSIZE(szName)))
        return NULL;

    /* As it was shown: a very long one is cut short in the dialog, and loses a space at its end. */
    StrTrimW(szOldName, L" \t");
    if (lstrcmpW(szName, szOldName) == 0)
        return NULL;

    Str_Copy(szNewRel, ARRAYSIZE(szNewRel), szRel);
    if (!PathRemoveFileSpecW(szNewRel))
        szNewRel[0] = L'\0';
    Path_Join(szNewRel, ARRAYSIZE(szNewRel), szNewRel, szName);

    if (IsTaken(szRel, szNewRel))
    {
        Msg_Show(hwndOwner, IDS_GROUPEXISTS, szName, NULL, MB_OK | MB_ICONWARNING);
        return NULL;
    }

    if (!RenameFolders(hwndOwner, szRel, szNewRel))
    {
        Msg_Show(hwndOwner, IDS_GROUPFAIL, pg->pszName, NULL, MB_OK | MB_ICONERROR);
        Workspace_Reload(NULL, FALSE);
        return NULL;
    }

    MoveGroups(szRel, szNewRel);
    Workspace_Reload(NULL, FALSE);
    return Model_FindGroup(&g_model, szNewRel);
}

/* ---- Deleting ---- */

/* A group is deleted with its folder, and so with all that is in there. Says why if it cannot be. */
static BOOL HoldsNoGroup(HWND hwndOwner, const PMGROUP *pg)
{
    WCHAR szInside[2 * MAX_PATH];

    switch (StartMenu_LookInside(pg, szInside, ARRAYSIZE(szInside)))
    {
    case INSIDE_NOTHING:
        return TRUE;

    case INSIDE_GROUP:
        Msg_Show(hwndOwner, IDS_GROUPHOLDS, pg->pszName, szInside, MB_OK | MB_ICONINFORMATION);
        break;

    default:
        Msg_Show(hwndOwner, IDS_GROUPUNREAD, pg->pszName, NULL, MB_OK | MB_ICONEXCLAMATION);
        break;
    }

    return FALSE;
}

void Groups_Delete(HWND hwndOwner, PMGROUP *pg, BOOL fForever)
{
    WCHAR szFolder[2][MAX_PATH];
    WCHAR szNextRel[MAX_PATH];
    WCHAR szIcon[MAX_PATH + 16];
    WCHAR szReach[256];
    BOOL fShared, fDone = TRUE;
    BOOL fCurrent = (pg == Workspace_GetActive());
    UINT idsQuestion;
    int fCommon;

    if (!IsChangeable(hwndOwner, pg))
        return;

    /* The disk is asked, not the model: an installer may have been there since. */
    if (!HoldsNoGroup(hwndOwner, pg))
        return;

    for (fCommon = 0; fCommon < 2; fCommon++)
    {
        if (!StartMenu_FindFolder(pg->pszRel, fCommon, szFolder[fCommon], MAX_PATH))
            szFolder[fCommon][0] = L'\0';
    }

    fShared = szFolder[TRUE][0] != L'\0';
    if (fForever)
        idsQuestion = fShared ? IDS_DESTROYSHARED : IDS_DESTROYGROUP;
    else
        idsQuestion = fShared ? IDS_DELETESHARED : IDS_DELETEGROUP;

    /* Workspaces may be off now, but the user has made some, and would miss it there. */
    Str_Copy(szReach, ARRAYSIZE(szReach), fShared ? L"" : Str_Load(IDS_ONLYYOURS));
    if (Workspaces_HasOthers())
        Str_Cat(szReach, ARRAYSIZE(szReach), Str_Load(IDS_WS_ALSO));

    if (Msg_Show(hwndOwner, idsQuestion, pg->pszName, szReach,
        MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) != IDOK)
        return;

    /* Once more: the question may have been open for a while. */
    if (!HoldsNoGroup(hwndOwner, pg))
        return;

    /* If they were on it, the user goes on from the group beside it. */
    GroupOrder_GetNeighbour(pg, szNextRel, ARRAYSIZE(szNextRel));

    /* The shared one first here too. */
    for (fCommon = 1; fDone && fCommon >= 0; fCommon--)
    {
        if (szFolder[fCommon][0] != L'\0')
            fDone = g_sysint.FileOperation(hwndOwner, fForever ? FILEOP_DESTROY : FILEOP_DELETE,
                szFolder[fCommon], NULL);
    }

    if (fDone)
    {
        Settings_GetGroupIcon(pg->pszRel, szIcon, ARRAYSIZE(szIcon));
        Settings_ForgetGroup(pg->pszRel);
        PhotoIcon_Forget(szIcon);
    }

    Workspace_Reload(fDone && fCurrent ? szNextRel : NULL, FALSE);
}
