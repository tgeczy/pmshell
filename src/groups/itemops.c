/*
 * ITEMOPS.C
 *   The commands of the File menu that act on the selected item or on
 *   the current group.
 *
 *   Items are shortcut files and groups are folders, so every change is
 *   an ordinary file operation done by the shell: deleted items go to
 *   the Recycle Bin unless the user wants them gone for good, and a change to the Start Menu shared by all users
 *   asks for administrator rights the way it does anywhere else.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "itemops.h"
#include "apps.h"
#include "desktop.h"
#include "dialogs.h"
#include "group.h"
#include "logon.h"
#include "numberdlg.h"
#include "numberkeys.h"
#include "places.h"
#include "search.h"
#include "setfind.h"
#include "settings.h"
#include "shortcut.h"
#include "shortcutkeys.h"
#include "startmenu.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"
#include "a11y.h"
#include "itemorder.h"
#include "newitemdlg.h"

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

/* For what is done to a program. A setting of Windows, or a line between, is only to be opened; then it says so. */
static BOOL GetProgram(HWND hwndOwner, SELECTION *psel)
{
    if (!GetSelection(hwndOwner, psel))
        return FALSE;
    if (psel->pi->nKind == ITEM_PROGRAM)
        return TRUE;

    Msg_Show(hwndOwner, IDS_FIND_ONLYOPEN, psel->pi->pszName, NULL, MB_OK | MB_ICONINFORMATION);
    return FALSE;
}

/*
 * For what is done to a file: an app is none, and the user is told. Nor is
 * a place such as the Recycle Bin or the user's whole folder, which must
 * never be moved or deleted from here.
 */
static BOOL GetFileSelection(HWND hwndOwner, SELECTION *psel)
{
    if (!GetProgram(hwndOwner, psel))
        return FALSE;

    if (psel->pi->fPlace)
    {
        Msg_Show(hwndOwner, IDS_PLACEFIXED, psel->pi->pszName, NULL, MB_OK | MB_ICONINFORMATION);
        return FALSE;
    }

    if (!psel->pgHome->fApps)
        return TRUE;

    Msg_Show(hwndOwner, IDS_APPSFIXED, psel->pgHome->pszName, NULL, MB_OK | MB_ICONINFORMATION);
    return FALSE;
}

/* Reads a changed group from disk again and shows it. */
void Items_GroupChanged(PMGROUP *pg)
{
    WCHAR szChosen[MAX_PATH] = L"";
    int iItem = GroupWnd_GetSelection(pg);

    if (iItem >= 0 && (UINT)iItem < pg->cItems)
        Str_Copy(szChosen, ARRAYSIZE(szChosen), pg->pItems[iItem].pszPath);

    if (pg->fDesktop)
        Desktop_Rescan(pg);
    else
        StartMenu_RescanGroup(pg);
    GroupWnd_Refresh(pg);

    /* The refresh keeps the place in the list; an item that is still there may have another one now. */
    iItem = Model_FindItemByPath(pg, szChosen);
    if (iItem >= 0)
        GroupWnd_Select(pg, iItem);

    ShortcutKeys_Update();
}

void Items_UpdateDesktop(void)
{
    PMGROUP *pg = Desktop_GetGroup();

    if (pg == NULL || !Desktop_HasChanged())
        return;

    Items_GroupChanged(pg);
    Search_Update();
}

/* Where something new in the group is put. */
BOOL Items_GetFolderFor(const PMGROUP *pg, WCHAR *pszOut, UINT cchOut)
{
    return pg->fDesktop ? Desktop_GetUserFolder(pszOut, cchOut) : StartMenu_GetUserFolder(pg, pszOut, cchOut);
}

/* ---- Open ---- */

static BOOL s_fOpened;      /* since Items_SortOpened */

/*
 * As the shell: a folder, or a shortcut to one. Windows is not asked who opens
 * it: for a shortcut it takes the command that stands first in the menu of a
 * folder, and NordVPN puts its own there.
 */
static BOOL OpenFolder(const WCHAR *pszPath)
{
    WCHAR szManager[MAX_PATH];
    WCHAR szFolder[MAX_PATH];
    WCHAR szCommand[2 * MAX_PATH + 32];

    if (!g_sysint.IsShell() || !Logon_HasFolders() || !Items_IsFileManagerChosen(szManager, ARRAYSIZE(szManager)))
        return FALSE;

    if (!Shortcut_GetFolder(pszPath, szFolder, ARRAYSIZE(szFolder)))
    {
        if (!PathIsDirectoryW(pszPath))
            return FALSE;
        Str_Copy(szFolder, ARRAYSIZE(szFolder), pszPath);
    }

    Str_Copy(szCommand, ARRAYSIZE(szCommand), L"\"");
    Str_Cat(szCommand, ARRAYSIZE(szCommand), szManager);
    Str_Cat(szCommand, ARRAYSIZE(szCommand), L"\" /folder \"");
    Str_Cat(szCommand, ARRAYSIZE(szCommand), szFolder);
    Str_Cat(szCommand, ARRAYSIZE(szCommand), L"\"");
    return g_sysint.StartCommand(szCommand);
}

BOOL Items_Start(HWND hwndOwner, const WCHAR *pszPath, UINT fHow)
{
    if (SetFind_IsSetting(pszPath))
        return SetFind_Open(hwndOwner, pszPath);

    ItemOrder_CountOpened(pszPath);
    s_fOpened = TRUE;

    /* Apps do not run as administrator. */
    return Apps_OpenIfApp(pszPath) || (fHow == LAUNCH_NORMAL && OpenFolder(pszPath)) ||
        g_sysint.Launch(hwndOwner, pszPath, fHow);
}

void Items_Launch(HWND hwndOwner, const WCHAR *pszPath, UINT fHow)
{
    if (Items_Start(hwndOwner, pszPath, fHow) && g_settings.fMinOnRun && !(fHow & LAUNCH_MINIMIZED))
        ShowWindow(g_hwndFrame, SW_MINIMIZE);
}

void Items_Open(HWND hwndOwner, UINT fHow)
{
    SELECTION sel;
    PMGROUP *pg = Workspace_GetActive();

    /* Open on a group's icon opens the group. */
    if (pg != NULL && pg->hwnd != NULL && IsIconic(pg->hwnd))
    {
        Workspace_VisitGroup(pg);
        return;
    }

    if (!GetSelection(hwndOwner, &sel))
        return;

    if (sel.pi->nKind == ITEM_LINE)
        Search_OpenLine(sel.pi);
    else
    {
        WCHAR szPath[MAX_PATH];

        /* A copy: the results may be collected afresh while it opens. */
        Str_Copy(szPath, ARRAYSIZE(szPath), sel.pi->pszPath);
        Items_Launch(hwndOwner, szPath, fHow);
    }
}

BOOL Items_GetFileManager(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szFolder[MAX_PATH];
    DWORD cch = GetModuleFileNameW(NULL, szFolder, ARRAYSIZE(szFolder));

    if (cch == 0 || cch >= ARRAYSIZE(szFolder))
        return FALSE;

    PathRemoveFileSpecW(szFolder);
    Path_Join(pszOut, cchOut, szFolder, L"winfile.exe");
    return TRUE;
}

void Items_OpenFileManager(HWND hwndOwner)
{
    WCHAR szPath[MAX_PATH];

    if (Items_GetFileManager(szPath, ARRAYSIZE(szPath)))
        Items_Launch(hwndOwner, szPath, FALSE);
}

/* Where Windows+E is to begin; the words are in winfile/src/wfmenu.h. */
static void GetStartArguments(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szFolder[MAX_PATH];

    Str_Copy(szFolder, ARRAYSIZE(szFolder), g_settings.szStartFolder);
    pszOut[0] = L'\0';

    switch (g_settings.nFileManagerStart)
    {
    case FILEMAN_LAST:
        return;

    case FILEMAN_USERFOLDER:
        if (FAILED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, szFolder)))
            break;
        /* fall through */

    case FILEMAN_FOLDER:
        Str_Copy(pszOut, cchOut, L" /start \"");
        Str_Cat(pszOut, cchOut, szFolder);
        Str_Cat(pszOut, cchOut, L"\"");
        return;
    }

    Str_Copy(pszOut, cchOut, L" /drives");
}

static BOOL OpenAtStart(void)
{
    WCHAR szPath[MAX_PATH];
    WCHAR szArguments[MAX_PATH + 16];
    WCHAR szCommand[2 * MAX_PATH + 32];

    if (!Items_GetFileManager(szPath, ARRAYSIZE(szPath)))
        return FALSE;

    GetStartArguments(szArguments, ARRAYSIZE(szArguments));

    Str_Copy(szCommand, ARRAYSIZE(szCommand), L"\"");
    Str_Cat(szCommand, ARRAYSIZE(szCommand), szPath);
    Str_Cat(szCommand, ARRAYSIZE(szCommand), L"\"");
    Str_Cat(szCommand, ARRAYSIZE(szCommand), szArguments);
    return g_sysint.StartCommand(szCommand);
}

BOOL Items_IsFileManagerChosen(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szPath[MAX_PATH];

    if (g_settings.fFoldersInExplorer || !Items_GetFileManager(szPath, ARRAYSIZE(szPath)) || !PathFileExistsW(szPath))
        return FALSE;

    if (pszOut != NULL)
        Str_Copy(pszOut, cchOut, szPath);
    return TRUE;
}

/* In quotes, a path can have spaces; it cannot have a quote. */
BOOL Items_ShowInFolder(const WCHAR *pszPath)
{
    WCHAR szManager[MAX_PATH];
    WCHAR szCommand[2 * MAX_PATH + 32];

    if (Items_IsFileManagerChosen(szManager, ARRAYSIZE(szManager)))
    {
        Str_Copy(szCommand, ARRAYSIZE(szCommand), L"\"");
        Str_Cat(szCommand, ARRAYSIZE(szCommand), szManager);
        Str_Cat(szCommand, ARRAYSIZE(szCommand), L"\" /select \"");
    }
    else
        Str_Copy(szCommand, ARRAYSIZE(szCommand), L"explorer.exe /select,\"");
    Str_Cat(szCommand, ARRAYSIZE(szCommand), pszPath);
    Str_Cat(szCommand, ARRAYSIZE(szCommand), L"\"");
    return g_sysint.StartCommand(szCommand);
}

void Items_OpenFolders(HWND hwndOwner)
{
    WCHAR szPath[MAX_PATH];

    if (!g_settings.fFoldersInExplorer)
    {
        /* If it does not start, the other way says why. */
        if (!OpenAtStart())
            Items_OpenFileManager(hwndOwner);
        else if (g_settings.fMinOnRun)
            ShowWindow(g_hwndFrame, SW_MINIMIZE);
    }
    else if (g_settings.nExplorerStart == EXPLORER_USERFOLDER &&
        SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, szPath)))
        Items_Launch(hwndOwner, szPath, LAUNCH_NORMAL);
    /* It may be on a drive that is away for now. */
    else if (g_settings.nExplorerStart == EXPLORER_FOLDER && PathIsDirectoryW(g_settings.szStartFolder))
        Items_Launch(hwndOwner, g_settings.szStartFolder, FALSE);
    else
        Items_Launch(hwndOwner, PLACE_THISPC, FALSE);
}

/* ---- Move, copy, rename, delete, properties ---- */

static void Transfer(HWND hwndOwner, const SELECTION *psel, PMGROUP *pgTarget, BOOL fMove)
{
    WCHAR szToFolder[MAX_PATH];
    WCHAR szPath[MAX_PATH], szNewPath[MAX_PATH];
    BOOL fFolder;

    if (!Items_GetFolderFor(pgTarget, szToFolder, ARRAYSIZE(szToFolder)))
    {
        Msg_Show(hwndOwner, IDS_CREATEFAIL, pgTarget->pszName, NULL, MB_OK | MB_ICONERROR);
        return;
    }

    /* From the Desktop. In the Start Menu a folder is a group. */
    Str_Copy(szPath, ARRAYSIZE(szPath), psel->pi->pszPath);
    fFolder = PathIsDirectoryW(szPath) != 0;
    g_sysint.FileOperation(hwndOwner, fMove ? FILEOP_MOVE : FILEOP_COPY, szPath, szToFolder);
    if (Path_Join(szNewPath, ARRAYSIZE(szNewPath), szToFolder, PathFindFileNameW(szPath)))
        NumberKeys_OnMoved(szPath, szNewPath);

    if (fFolder)
    {
        Workspace_Reload(NULL, FALSE);
        return;
    }

    Items_GroupChanged(psel->pgHome);
    Items_GroupChanged(pgTarget);
    Search_Update();
}

void Items_MoveOrCopy(HWND hwndOwner, BOOL fMove)
{
    SELECTION sel;
    PMGROUP *pgTarget;
    UINT i, cTargets = 0;

    if (!GetFileSelection(hwndOwner, &sel))
        return;

    for (i = 0; i < g_model.cGroups; i++)
        cTargets += !g_model.ppGroups[i]->fApps && g_model.ppGroups[i] != sel.pgHome;

    if (cTargets == 0)
    {
        Msg_Show(hwndOwner, IDS_NOOTHERGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return;
    }

    pgTarget = Dlg_PickGroup(hwndOwner, fMove ? IDS_MOVETITLE : IDS_COPYTITLE, sel.pgHome);
    if (pgTarget != NULL)
        Transfer(hwndOwner, &sel, pgTarget, fMove);
}

void Items_MoveOrCopyTo(HWND hwndOwner, PMGROUP *pgTarget, BOOL fMove)
{
    SELECTION sel;

    if (GetFileSelection(hwndOwner, &sel) && pgTarget != sel.pgHome)
        Transfer(hwndOwner, &sel, pgTarget, fMove);
}

/* What follows the name of a file. A folder's name may have a dot too, but is all name. */
static const WCHAR *GetExtension(const WCHAR *pszPath)
{
    return PathIsDirectoryW(pszPath) ? L"" : PathFindExtensionW(pszPath);
}

/* The name as the user reads it, but without the extension: that stays as it is. */
static void GetNameToEdit(const PMITEM *pi, WCHAR *pszOut, UINT cchOut)
{
    const WCHAR *pszExt = GetExtension(pi->pszPath);
    int cchExt = lstrlenW(pszExt);
    int cch;

    Str_Copy(pszOut, cchOut, pi->pszName);
    cch = lstrlenW(pszOut);
    if (cch > cchExt && lstrcmpiW(pszOut + cch - cchExt, pszExt) == 0)
        pszOut[cch - cchExt] = L'\0';

    StrTrimW(pszOut, L" \t");
}

void Items_Rename(HWND hwndOwner)
{
    WCHAR szName[MAX_PATH];
    WCHAR szOldName[MAX_PATH];
    WCHAR szPath[MAX_PATH];
    WCHAR szNewPath[MAX_PATH];
    const WCHAR *pszExt;
    SELECTION sel;
    int iItem;

    if (!GetFileSelection(hwndOwner, &sel))
        return;

    /* In the results of a search its name has that of the group behind it. */
    iItem = Model_FindItemByPath(sel.pgHome, sel.pi->pszPath);
    GetNameToEdit(iItem >= 0 ? &sel.pgHome->pItems[iItem] : sel.pi, szOldName, ARRAYSIZE(szOldName));
    Str_Copy(szName, ARRAYSIZE(szName), szOldName);
    if (!Dlg_AskName(hwndOwner, IDS_RENAMEITEMTITLE, IDS_ITEMNAMELABEL, szName, ARRAYSIZE(szName)) ||
        lstrcmpW(szName, szOldName) == 0)
        return;

    Str_Copy(szPath, ARRAYSIZE(szPath), sel.pi->pszPath);
    pszExt = GetExtension(szPath);
    Str_Copy(szNewPath, ARRAYSIZE(szNewPath), szPath);
    PathRemoveFileSpecW(szNewPath);

    if (lstrlenW(szNewPath) + 1 + lstrlenW(szName) + lstrlenW(pszExt) >= MAX_PATH)
    {
        Msg_Show(hwndOwner, IDS_CREATEFAIL, szName, NULL, MB_OK | MB_ICONERROR);
        return;
    }

    Path_Join(szNewPath, ARRAYSIZE(szNewPath), szNewPath, szName);
    Str_Cat(szNewPath, ARRAYSIZE(szNewPath), pszExt);

    /* A change of capitals only is the same file. */
    if (lstrcmpiW(szPath, szNewPath) != 0 && PathFileExistsW(szNewPath))
    {
        Msg_Show(hwndOwner, IDS_ITEMEXISTS, szName, sel.pgHome->pszName, MB_OK | MB_ICONWARNING);
        return;
    }

    g_sysint.FileOperation(hwndOwner, FILEOP_RENAME, szPath, szNewPath);
    NumberKeys_OnMoved(szPath, szNewPath);
    if (PathFileExistsW(szNewPath))
        ItemOrder_OnRenamed(sel.pgHome, szPath, szNewPath);

    Items_GroupChanged(sel.pgHome);
    Search_Update();

    /* The list is in order of name, so the item may have another place now. */
    iItem = Model_FindItemByPath(sel.pg, szNewPath);
    if (iItem >= 0)
        GroupWnd_Select(sel.pg, iItem);
}

void Items_ChooseNumber(HWND hwndOwner)
{
    WCHAR szPath[MAX_PATH], szName[MAX_PATH];
    SELECTION sel;

    /* Beside Explorer the keys are its own. */
    if (!g_sysint.IsShell() || !GetProgram(hwndOwner, &sel))
        return;

    Str_Copy(szPath, ARRAYSIZE(szPath), sel.pi->pszPath);
    NumberKeys_GetProgramName(szPath, szName, ARRAYSIZE(szName));
    NumberDlg_Show(hwndOwner, szPath, szName);
}

/* Who will miss the item: "This changes only your own Start Menu. " */
static const WCHAR *TellWhose(const WCHAR *pszPath)
{
    switch (StartMenu_WhoseIs(pszPath))
    {
    case WHOSE_YOURS:
        return Str_Load(IDS_ONLYYOURS);
    case WHOSE_BOTH:
        return Str_Load(IDS_YOURSOFTWO);
    case WHOSE_EVERYONES:
        return Str_Load(IDS_FOREVERYONE);
    }
    return NULL;
}

void Items_Delete(HWND hwndOwner, BOOL fForever)
{
    SELECTION sel;

    if (!GetFileSelection(hwndOwner, &sel))
        return;

    /*
     * We ask ourselves: the Recycle Bin may be set to take things without
     * a word. OK and Cancel rather than Yes and No, because a box with no
     * Cancel button does not close on Escape.
     */
    if (Msg_ShowThree(hwndOwner, fForever ? IDS_DESTROYITEM : IDS_CONFIRMDELETE, sel.pi->pszName, sel.pgHome->pszName,
        TellWhose(sel.pi->pszPath), MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) != IDOK)
        return;

    g_sysint.FileOperation(hwndOwner, fForever ? FILEOP_DESTROY : FILEOP_DELETE, sel.pi->pszPath, NULL);

    Items_GroupChanged(sel.pgHome);
    Search_Update();
}

void Items_Properties(HWND hwndOwner)
{
    SELECTION sel;

    if (!GetProgram(hwndOwner, &sel))
        return;

    /* A place has them as well. */
    if (sel.pi->fPlace || GetFileSelection(hwndOwner, &sel))
        g_sysint.ShowProperties(hwndOwner, sel.pi->pszPath);
}

/* ---- The order in a group ---- */

/* The same items in the order the group has now; the user stays on theirs. */
static void PutInOrder(PMGROUP *pg)
{
    WCHAR **ppszBefore = Mem_Alloc((pg->cItems + 1) * sizeof(*ppszBefore));
    int iItem = GroupWnd_GetChosen(pg);
    BOOL fMoved = ppszBefore == NULL;
    WCHAR szChosen[MAX_PATH] = L"";
    UINT i;

    if (iItem >= 0 && (UINT)iItem < pg->cItems)
        Str_Copy(szChosen, ARRAYSIZE(szChosen), pg->pItems[iItem].pszPath);

    for (i = 0; ppszBefore != NULL && i < pg->cItems; i++)
        ppszBefore[i] = pg->pItems[i].pszPath;
    ItemOrder_Sort(pg);
    for (i = 0; ppszBefore != NULL && i < pg->cItems; i++)
        fMoved = fMoved || ppszBefore[i] != pg->pItems[i].pszPath;
    Mem_Free(ppszBefore);

    if (fMoved)
        GroupWnd_RefreshOn(pg, max(0, Model_FindItemByPath(pg, szChosen)));
}

/* The group whose order is to change; if there is none, says so. */
static PMGROUP *GetGroupToSort(HWND hwndOwner)
{
    PMGROUP *pg = Workspace_GetActive();

    if (pg != NULL && !pg->fResults)
        return pg;

    Msg_Show(hwndOwner, pg == NULL ? IDS_NOGROUP : IDS_RESULTSORDER, NULL, NULL, MB_OK | MB_ICONINFORMATION);
    return NULL;
}

void Items_SortBy(HWND hwndOwner, int nOrder)
{
    PMGROUP *pg = GetGroupToSort(hwndOwner);

    if (pg == NULL)
        return;
    ItemOrder_Set(pg, nOrder);
    PutInOrder(pg);
}

void Items_MoveInGroup(HWND hwndOwner, BOOL fUp)
{
    PMGROUP *pg = GetGroupToSort(hwndOwner);
    SELECTION sel;
    int iItem, iTo;

    if (pg == NULL)
        return;

    /* On an icon nobody sees which item it would be. */
    if (pg->hwnd == NULL || IsIconic(pg->hwnd))
    {
        Msg_Show(hwndOwner, IDS_NOITEM, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!GetSelection(hwndOwner, &sel))
        return;

    iItem = GroupWnd_GetSelection(pg);
    iTo = ItemOrder_Move(pg, iItem, fUp);

    /* At the end already: the name once more, and no silence. */
    if (iTo < 0)
        A11y_TellListItem(pg->hwndList);
    else
        GroupWnd_SwapItems(pg, iItem, iTo);
}

void Items_SortOpened(void)
{
    UINT i;

    if (!s_fOpened)
        return;
    s_fOpened = FALSE;

    for (i = 0; i < g_model.cGroups; i++)
    {
        if (ItemOrder_Get(g_model.ppGroups[i]) == ITEMS_BYOPENED)
            PutInOrder(g_model.ppGroups[i]);
    }
}

/* ---- New item ---- */

void Items_New(HWND hwndOwner)
{
    static NEWITEM s_new;
    NEWSHORTCUT ns;
    WCHAR szFolder[MAX_PATH];
    WCHAR szLinkFile[MAX_PATH];
    PMGROUP *pg = Workspace_GetActive();

    /* A new item needs a real group to go in; search results are not one. */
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

    if (!NewItemDlg_Show(hwndOwner, &s_new))
        return;
    ZeroMemory(&ns, sizeof(ns));

    if (!Items_GetFolderFor(pg, szFolder, ARRAYSIZE(szFolder)))
    {
        Msg_Show(hwndOwner, IDS_CREATEFAIL, pg->pszName, NULL, MB_OK | MB_ICONERROR);
        return;
    }

    if (!Path_Join(szLinkFile, ARRAYSIZE(szLinkFile) - 4, szFolder, s_new.szName))
    {
        Msg_Show(hwndOwner, IDS_CREATEFAIL, s_new.szName, NULL, MB_OK | MB_ICONERROR);
        return;
    }
    Str_Cat(szLinkFile, ARRAYSIZE(szLinkFile), L".lnk");

    if (PathFileExistsW(szLinkFile))
    {
        Msg_Show(hwndOwner, IDS_ITEMEXISTS, s_new.szName, pg->pszName, MB_OK | MB_ICONWARNING);
        return;
    }

    ns.pszCommand = s_new.szCommand;
    ns.pszFolder = s_new.szFolder;
    ns.wKey = s_new.wKey;
    ns.fMinimized = s_new.fMinimized;
    ns.pszIconFile = s_new.szIconFile;
    ns.iIcon = s_new.iIcon;
    if (!Shortcut_CreateFrom(szLinkFile, &ns))
    {
        Msg_Show(hwndOwner, IDS_CREATEFAIL, s_new.szName, NULL, MB_OK | MB_ICONERROR);
        return;
    }

    Items_GroupChanged(pg);
    Workspace_OpenGroup(pg, Model_FindItemByPath(pg, szLinkFile));
}
