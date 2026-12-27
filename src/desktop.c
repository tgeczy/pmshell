/*
 * DESKTOP.C
 *   The Desktop as a group.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "desktop.h"
#include "frame.h"
#include "startmenu.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"

enum { FOLDER_USER, FOLDER_COMMON, FOLDER_COUNT };

#define CLOCK_STEP  20000000        /* 2 s, in the units of FILETIME */

/* No folder can have this name, so a folder "Desktop" in the Start Menu is never taken for this one. */
static const WCHAR c_szRel[] = L"?Desktop";

static WCHAR    s_szFolders[FOLDER_COUNT][MAX_PATH];
static FILETIME s_aftRead[FOLDER_COUNT];    /* when the folders had last changed, as they were read */
static BOOL     s_fReadAgain;               /* and whether that says enough, see IsJustChanged */
static HWND     s_hwndCameFrom;             /* the window Windows+D was pressed in */

void Desktop_SetFolders(const WCHAR *pszUser, const WCHAR *pszCommon)
{
    Str_Copy(s_szFolders[FOLDER_USER], MAX_PATH, pszUser);
    Str_Copy(s_szFolders[FOLDER_COMMON], MAX_PATH, pszCommon);
}

static void FindFolders(void)
{
    if (s_szFolders[FOLDER_USER][0] != L'\0')
        return;

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, SHGFP_TYPE_CURRENT, s_szFolders[FOLDER_USER])))
        s_szFolders[FOLDER_USER][0] = L'\0';
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_COMMON_DESKTOPDIRECTORY, NULL, SHGFP_TYPE_CURRENT, s_szFolders[FOLDER_COMMON])))
        s_szFolders[FOLDER_COMMON][0] = L'\0';
}

/* A folder has a new time when something in it comes, goes or is renamed. All zero if it is not there. */
static void GetTimes(FILETIME *aft)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    int i;

    ZeroMemory(aft, FOLDER_COUNT * sizeof(*aft));

    for (i = 0; i < FOLDER_COUNT; i++)
    {
        if (s_szFolders[i][0] != L'\0' && GetFileAttributesExW(s_szFolders[i], GetFileExInfoStandard, &fad))
            aft[i] = fad.ftLastWriteTime;
    }
}

/*
 * TRUE if a folder has changed so shortly ago that one more change could
 * leave it with the same time: clocks go in steps, on some disks of 2 s.
 */
static BOOL IsJustChanged(const FILETIME *aft)
{
    ULARGE_INTEGER now, then;
    FILETIME ftNow;
    int i;

    GetSystemTimeAsFileTime(&ftNow);
    now.LowPart = ftNow.dwLowDateTime;
    now.HighPart = ftNow.dwHighDateTime;

    for (i = 0; i < FOLDER_COUNT; i++)
    {
        then.LowPart = aft[i].dwLowDateTime;
        then.HighPart = aft[i].dwHighDateTime;
        if (now.QuadPart >= then.QuadPart && now.QuadPart - then.QuadPart < CLOCK_STEP)
            return TRUE;
    }
    return FALSE;
}

void Desktop_GetFolder(BOOL fCommon, WCHAR *pszOut, UINT cchOut)
{
    FindFolders();
    Str_Copy(pszOut, cchOut, s_szFolders[fCommon ? FOLDER_COMMON : FOLDER_USER]);
}

BOOL Desktop_IsThere(void)
{
    FindFolders();
    return PathIsDirectoryW(s_szFolders[FOLDER_USER]) || PathIsDirectoryW(s_szFolders[FOLDER_COMMON]);
}

void Desktop_Rescan(PMGROUP *pg)
{
    WCHAR szName[MAX_PATH];
    WCHAR szPath[MAX_PATH];
    UINT cPlaces;
    int i;

    /* The times first: what changes while we read is then read again. */
    GetTimes(s_aftRead);
    s_fReadAgain = IsJustChanged(s_aftRead);
    Model_ClearItems(pg);

    /* First, as in Explorer. */
    for (i = 0; g_sysint.GetPlace((UINT)i, szName, ARRAYSIZE(szName), szPath, ARRAYSIZE(szPath)); i++)
    {
        if (Model_AddItem(pg, szName, szPath))
            pg->pItems[pg->cItems - 1].fPlace = TRUE;
    }
    cPlaces = pg->cItems;

    for (i = 0; i < FOLDER_COUNT; i++)
        StartMenu_ReadFolder(pg, s_szFolders[i], TRUE);

    Model_SortItems(pg, cPlaces);
}

void Desktop_AddGroup(PMMODEL *pm)
{
    PMGROUP *pg = Desktop_IsThere() ? Model_AddGroup(pm, c_szRel, Str_Load(IDS_DESKTOP)) : NULL;

    if (pg == NULL)
        return;

    pg->fDesktop = TRUE;
    Desktop_Rescan(pg);
    Model_SortGroups(pm);
}

BOOL Desktop_HasChanged(void)
{
    FILETIME aft[FOLDER_COUNT];
    int i;

    if (s_fReadAgain)
        return TRUE;

    GetTimes(aft);

    for (i = 0; i < FOLDER_COUNT; i++)
    {
        if (CompareFileTime(&aft[i], &s_aftRead[i]) != 0)
            return TRUE;
    }

    return FALSE;
}

BOOL Desktop_GetUserFolder(WCHAR *pszOut, UINT cchOut)
{
    Str_Copy(pszOut, cchOut, s_szFolders[FOLDER_USER]);
    return PathIsDirectoryW(pszOut);
}

PMGROUP *Desktop_GetGroup(void)
{
    return Model_FindGroup(&g_model, c_szRel);
}

BOOL Desktop_Show(void)
{
    PMGROUP *pg = Desktop_GetGroup();
    HWND hwndFront = g_sysint.GetFront();
    BOOL fHere = hwndFront == g_hwndFrame && !IsIconic(g_hwndFrame);

    if (pg == NULL)
        return FALSE;

    /* Behind a dialog of ours nothing can be opened. */
    if (!IsWindowEnabled(g_hwndFrame))
    {
        g_sysint.SwitchTo(g_hwndFrame);
        return TRUE;
    }

    if (fHere && pg == Workspace_GetActive() && pg->hwnd != NULL && !IsIconic(pg->hwnd))
    {
        if (s_hwndCameFrom != NULL && IsWindow(s_hwndCameFrom) && IsWindowVisible(s_hwndCameFrom))
            g_sysint.SwitchTo(s_hwndCameFrom);
        else
            Workspace_FocusActive();
        s_hwndCameFrom = NULL;
        return TRUE;
    }

    s_hwndCameFrom = g_sysint.IsInFront() ? NULL : hwndFront;

    /* An open menu would keep the keyboard. */
    if (fHere)
        EndMenu();

    /* Opened before PMShell comes forward, or a screen reader would hear of the last group on the way. */
    Workspace_VisitGroup(pg);
    if (!fHere)
    {
        Frame_ForgetFocus();
        g_sysint.SwitchTo(g_hwndFrame);
    }
    return TRUE;
}
