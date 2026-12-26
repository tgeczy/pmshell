/*
 * ITEMOPS.C
 *   The commands of the File menu that act on the selected item or on
 *   the current group.
 *
 *   Items are shortcut files and groups are folders, so every change is
 *   an ordinary file operation done by the shell: deleted items go to
 *   the Recycle Bin, and a change to the Start Menu shared by all users
 *   asks for administrator rights the way it does anywhere else.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "itemops.h"
#include "dialogs.h"
#include "group.h"
#include "search.h"
#include "settings.h"
#include "startmenu.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"

/* The item a command acts on. */
typedef struct SELECTION {
    PMGROUP *pg;        /* the window it is selected in */
    PMGROUP *pgHome;    /* the group it lives in; differs in search results */
    PMITEM  *pi;
} SELECTION;

/* Finds the selected item; if there is none, says so. */
static BOOL GetSelection(HWND hwndOwner, SELECTION *psel)
{
    int iItem;

    psel->pg = Workspace_GetActive();
    if (psel->pg == NULL)
    {
        Msg_Show(hwndOwner, IDS_NOGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return FALSE;
    }

    iItem = GroupWnd_GetSelection(psel->pg);
    if (iItem < 0 || (UINT)iItem >= psel->pg->cItems)
    {
        Msg_Show(hwndOwner, IDS_NOITEM, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return FALSE;
    }

    psel->pi = &psel->pg->pItems[iItem];
    psel->pgHome = psel->pi->pgHome ? psel->pi->pgHome : psel->pg;
    return TRUE;
}

/* Reads a changed group from disk again and shows it. */
static void GroupChanged(PMGROUP *pg)
{
    StartMenu_RescanGroup(pg);
    GroupWnd_Refresh(pg);
}

/* ---- Open ---- */

static void Launch(HWND hwndOwner, const WCHAR *pszPath, BOOL fAsAdministrator)
{
    if (g_sysint.Launch(hwndOwner, pszPath, fAsAdministrator) && g_settings.fMinOnRun)
        ShowWindow(g_hwndFrame, SW_MINIMIZE);
}

void Items_Open(HWND hwndOwner, BOOL fAsAdministrator)
{
    SELECTION sel;
    PMGROUP *pg = Workspace_GetActive();

    /* Open on a group's icon opens the group. */
    if (pg != NULL && pg->hwnd != NULL && IsIconic(pg->hwnd))
    {
        Workspace_OpenGroup(pg, -1);
        return;
    }

    if (GetSelection(hwndOwner, &sel))
        Launch(hwndOwner, sel.pi->pszPath, fAsAdministrator);
}

void Items_OpenFileManager(HWND hwndOwner)
{
    WCHAR szPath[MAX_PATH];

    if (GetModuleFileNameW(NULL, szPath, ARRAYSIZE(szPath)) == 0)
        return;

    PathRemoveFileSpecW(szPath);
    Path_Join(szPath, ARRAYSIZE(szPath), szPath, L"winfile.exe");
    Launch(hwndOwner, szPath, FALSE);
}

/* ---- Move, copy, delete, properties ---- */

void Items_MoveOrCopy(HWND hwndOwner, BOOL fMove)
{
    WCHAR szToFolder[MAX_PATH];
    SELECTION sel;
    PMGROUP *pgTarget;

    if (!GetSelection(hwndOwner, &sel))
        return;

    if (g_model.cGroups < 2)
    {
        Msg_Show(hwndOwner, IDS_NOOTHERGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return;
    }

    pgTarget = Dlg_PickGroup(hwndOwner, fMove ? IDS_MOVETITLE : IDS_COPYTITLE, sel.pgHome);
    if (pgTarget == NULL)
        return;

    if (!StartMenu_GetUserFolder(pgTarget, szToFolder, ARRAYSIZE(szToFolder)))
    {
        Msg_Show(hwndOwner, IDS_CREATEFAIL, pgTarget->pszName, NULL, MB_OK | MB_ICONERROR);
        return;
    }

    g_sysint.FileOperation(hwndOwner, fMove ? FILEOP_MOVE : FILEOP_COPY, sel.pi->pszPath, szToFolder);

    GroupChanged(sel.pgHome);
    GroupChanged(pgTarget);
    Search_Update();
}

void Items_Delete(HWND hwndOwner)
{
    SELECTION sel;

    if (!GetSelection(hwndOwner, &sel))
        return;

    /*
     * We ask ourselves: the Recycle Bin may be set to take things without
     * a word. OK and Cancel rather than Yes and No, because a box with no
     * Cancel button does not close on Escape.
     */
    if (Msg_Show(hwndOwner, IDS_CONFIRMDELETE, sel.pi->pszName, sel.pgHome->pszName,
        MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) != IDOK)
        return;

    g_sysint.FileOperation(hwndOwner, FILEOP_DELETE, sel.pi->pszPath, NULL);

    GroupChanged(sel.pgHome);
    Search_Update();
}

void Items_Properties(HWND hwndOwner)
{
    SELECTION sel;

    if (GetSelection(hwndOwner, &sel))
        g_sysint.ShowProperties(hwndOwner, sel.pi->pszPath);
}

/* ---- New item ---- */

/* Writes a shortcut file that runs the command line. */
static BOOL CreateShortcut(const WCHAR *pszLinkFile, const WCHAR *pszCommand)
{
    static WCHAR s_szProgram[COMMAND_CCH];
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

void Items_New(HWND hwndOwner)
{
    static WCHAR s_szCommand[COMMAND_CCH];
    WCHAR szName[MAX_PATH];
    WCHAR szFolder[MAX_PATH];
    WCHAR szLinkFile[MAX_PATH];
    PMGROUP *pg = Workspace_GetActive();

    /* A new item needs a real group to go in; search results are not one. */
    if (pg == NULL || pg->fResults)
    {
        Msg_Show(hwndOwner, IDS_NOGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return;
    }

    if (!Dlg_NewItem(hwndOwner, szName, ARRAYSIZE(szName) - 8, s_szCommand, ARRAYSIZE(s_szCommand)))
        return;

    if (!StartMenu_GetUserFolder(pg, szFolder, ARRAYSIZE(szFolder)))
    {
        Msg_Show(hwndOwner, IDS_CREATEFAIL, pg->pszName, NULL, MB_OK | MB_ICONERROR);
        return;
    }

    Path_Join(szLinkFile, ARRAYSIZE(szLinkFile), szFolder, szName);
    Str_Cat(szLinkFile, ARRAYSIZE(szLinkFile), L".lnk");

    if (PathFileExistsW(szLinkFile))
    {
        Msg_Show(hwndOwner, IDS_ITEMEXISTS, szName, pg->pszName, MB_OK | MB_ICONWARNING);
        return;
    }

    if (!CreateShortcut(szLinkFile, s_szCommand))
    {
        Msg_Show(hwndOwner, IDS_CREATEFAIL, szName, NULL, MB_OK | MB_ICONERROR);
        return;
    }

    GroupChanged(pg);
    Workspace_OpenGroup(pg, Model_FindItemByPath(pg, szLinkFile));
}

/* ---- New group ---- */

void Groups_New(HWND hwndOwner)
{
    WCHAR szName[MAX_PATH];

    if (!Dlg_NewGroup(hwndOwner, szName, ARRAYSIZE(szName) / 2))
        return;

    if (Model_FindGroup(&g_model, szName) != NULL)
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
    Workspace_Reload(szName);
}
