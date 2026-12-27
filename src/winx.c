/*
 * WINX.C
 *   The menu on Windows+X.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "winx.h"
#include "desktop.h"
#include "apphost.h"
#include "exitwin.h"
#include "itemops.h"
#include "settings.h"
#include "sysint.h"
#include "util.h"

#define ENTRIES_MAX     64
#define NAME_CCH        128
#define ID_FIRST        1           /* of the entries; 0 is a menu that was left */
#define ID_LEAVE        1000        /* and an EXITWIN_* */

/* What an entry does. */
enum {
    DO_START,           /* the shortcut itself */
    DO_SETTINGS,        /* a page of Settings */
    DO_TERMINAL,
    DO_RUN,
    DO_FIND,
    DO_FILEMANAGER,
    DO_DESKTOP
};

typedef struct ENTRY {
    WCHAR szPath[MAX_PATH];
    WCHAR szName[NAME_CCH];         /* as the menu shows it, with its & */
    int   nDo;
    const WCHAR *pszPage;           /* for DO_SETTINGS */
    BOOL  fAdmin;
} ENTRY;

typedef struct ENTRYLIST {
    ENTRY aEntries[ENTRIES_MAX];
    UINT  c;
    BOOL  fPowerShell;              /* there are shortcuts to it */
    BOOL  fTerminal;                /* Windows Terminal is installed */
} ENTRYLIST;

static const WCHAR c_szPrompt[] = L"Command Prompt.lnk";
static const WCHAR c_szPowerShell[] = L"Windows PowerShell.lnk";
static const WCHAR c_szMobility[] = L"Mobility Center.lnk";

/*
 * What Windows puts in the folder, by the file name after the number. The
 * file names are the same in every language. chKey is the letter it has
 * in Windows' own menu.
 */
static const struct {
    const WCHAR *pszFile;
    WCHAR chKey;
    int   nDo;
    const WCHAR *pszPage;
    UINT  idsNew;                   /* its name where Settings can open; 0 keeps the one Windows gives it */
    WCHAR chNew;
} c_aKnown[] = {
    { L"AppsAndFeatures.lnk",       L'F', DO_SETTINGS,    L"ms-settings:appsfeatures",   IDS_WINX_APPS,     L'P' },
    { L"PowerAndSleep.lnk",         L'O', DO_SETTINGS,    L"ms-settings:powersleep",     0,                 L'O' },
    { L"SystemAbout.lnk",           L'Y', DO_SETTINGS,    L"ms-settings:about",          0,                 L'Y' },
    { L"NetworkStatus.lnk",         L'W', DO_SETTINGS,    L"ms-settings:network-status", 0,                 L'W' },
    { L"Control Panel.lnk",         L'P', DO_SETTINGS,    APP_SETTINGS,                  IDS_WINX_SETTINGS, L'N' },
    { L"Programs and Features.lnk", L'F', DO_START,       NULL, 0, L'F' },
    { c_szMobility,                 L'B', DO_START,       NULL, 0, L'B' },
    { L"Power Options.lnk",         L'O', DO_START,       NULL, 0, L'O' },
    { L"Event Viewer.lnk",          L'V', DO_START,       NULL, 0, L'V' },
    { L"System.lnk",                L'Y', DO_START,       NULL, 0, L'Y' },
    { L"Device Manager.lnk",        L'M', DO_START,       NULL, 0, L'M' },
    { L"Network Connections.lnk",   L'W', DO_START,       NULL, 0, L'W' },
    { L"Disk Management.lnk",       L'K', DO_START,       NULL, 0, L'K' },
    { L"Computer Management.lnk",   L'G', DO_START,       NULL, 0, L'G' },
    { c_szPrompt,                   L'C', DO_START,       NULL, 0, L'C' },
    { c_szPowerShell,               L'I', DO_START,       NULL, 0, L'I' },
    { L"Task Manager.lnk",          L'T', DO_START,       NULL, 0, L'T' },
    { L"Windows Explorer.lnk",      L'E', DO_FILEMANAGER, NULL, 0, L'E' },
    { L"File Explorer.lnk",         L'E', DO_FILEMANAGER, NULL, 0, L'E' },
    { L"Search.lnk",                L'S', DO_FIND,        NULL, 0, L'S' },
    { L"Run.lnk",                   L'R', DO_RUN,         NULL, 0, L'R' },
    { L"Desktop.lnk",               L'D', DO_DESKTOP,     NULL, 0, L'D' },
};

/* The ways to leave Windows, in the order and with the letters of Windows' own menu. */
static const struct {
    int   nHow;
    UINT  ids;
    WCHAR chKey;
} c_aLeave[] = {
    { EXITWIN_SIGNOUT,   IDS_EXIT_SIGNOUT,   L'I' },
    { EXITWIN_SLEEP,     IDS_EXIT_SLEEP,     L'S' },
    { EXITWIN_HIBERNATE, IDS_EXIT_HIBERNATE, L'H' },
    { EXITWIN_SHUTDOWN,  IDS_EXIT_SHUTDOWN,  L'U' },
    { EXITWIN_RESTART,   IDS_EXIT_RESTART,   L'R' },
};

static WCHAR s_szFolder[MAX_PATH];
static WCHAR s_szDefault[MAX_PATH]; /* what Windows gives a new account */
static WCHAR s_szTerminal[MAX_PATH];
static BOOL  s_fOpen;               /* the menu is on the screen */

/* ---- Where it all is ---- */

void WinX_SetFolder(const WCHAR *pszFolder, const WCHAR *pszDefault, const WCHAR *pszTerminal)
{
    Str_Copy(s_szFolder, ARRAYSIZE(s_szFolder), pszFolder);
    Str_Copy(s_szDefault, ARRAYSIZE(s_szDefault), pszDefault);
    Str_Copy(s_szTerminal, ARRAYSIZE(s_szTerminal), pszTerminal);
}

#define DEFAULT_USER    ((HANDLE)(LONG_PTR)-1)      /* SHGetFolderPathW takes this for the account new ones are made from */

static void FindFolder(void)
{
    WCHAR szLocal[MAX_PATH];

    if (s_szFolder[0] != L'\0' ||
        FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, SHGFP_TYPE_CURRENT, szLocal)))
        return;

    Path_Join(s_szFolder, ARRAYSIZE(s_szFolder), szLocal, L"Microsoft\\Windows\\WinX");
    Path_Join(s_szTerminal, ARRAYSIZE(s_szTerminal), szLocal, L"Microsoft\\WindowsApps\\wt.exe");

    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, DEFAULT_USER, SHGFP_TYPE_CURRENT, szLocal)))
        Path_Join(s_szDefault, ARRAYSIZE(s_szDefault), szLocal, L"Microsoft\\Windows\\WinX");
}

/* The user's folder. Explorer makes it at its first start, from the one for new accounts; without it, we read that one. */
static const WCHAR *GetFolder(void)
{
    FindFolder();
    return PathIsDirectoryW(s_szFolder) ? s_szFolder : s_szDefault;
}

BOOL WinX_IsThere(void)
{
    return PathIsDirectoryW(GetFolder());
}

/* ---- Reading the shortcuts ---- */

/* By the numbers of the characters: "04-1" comes after "04 ", which a comparison of words does not see. */
static int Compare(const WCHAR *psz1, const WCHAR *psz2)
{
    while (*psz1 != L'\0' && *psz1 == *psz2)
    {
        psz1++;
        psz2++;
    }

    return (int)*psz1 - (int)*psz2;
}

/* Puts it where it belongs: the last file of the last folder comes first. */
static void AddFile(ENTRYLIST *pel, const WCHAR *pszPath)
{
    UINT i;

    if (pel->c == ENTRIES_MAX)
        return;

    for (i = pel->c; i > 0 && Compare(pel->aEntries[i - 1].szPath, pszPath) < 0; i--)
        pel->aEntries[i] = pel->aEntries[i - 1];

    ZeroMemory(&pel->aEntries[i], sizeof(pel->aEntries[i]));
    Str_Copy(pel->aEntries[i].szPath, MAX_PATH, pszPath);
    pel->c++;
}

/* Every shortcut in the folder, or with fFolders in the folders in it. */
static void ReadFolder(ENTRYLIST *pel, const WCHAR *pszDir, BOOL fFolders)
{
    WCHAR szPath[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;

    if (!Path_Join(szPath, ARRAYSIZE(szPath), pszDir, fFolders ? L"Group*" : L"*.lnk"))
        return;

    hFind = FindFirstFileW(szPath, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do
    {
        BOOL fFolder = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

        if (fFolder != fFolders || !Path_Join(szPath, ARRAYSIZE(szPath), pszDir, fd.cFileName))
            continue;

        if (fFolder)
            ReadFolder(pel, szPath, FALSE);
        else
            AddFile(pel, szPath);
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

/* "01a - Windows PowerShell.lnk" is "Windows PowerShell.lnk". */
static const WCHAR *WithoutNumber(const WCHAR *pszPath)
{
    const WCHAR *pszFile = PathFindFileNameW(pszPath);
    const WCHAR *pszDash = StrStrW(pszFile, L" - ");

    return pszDash != NULL ? pszDash + 3 : pszFile;
}

/* A shortcut's own mark that its program runs as administrator: a bit of the flags at byte 20. */
static BOOL IsForAdmin(const WCHAR *pszPath)
{
    BYTE ab[24];
    DWORD cb = 0;
    HANDLE hFile = CreateFileW(pszPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (hFile == INVALID_HANDLE_VALUE)
        return FALSE;

    if (!ReadFile(hFile, ab, sizeof(ab), &cb, NULL))
        cb = 0;
    CloseHandle(hFile);

    return cb == sizeof(ab) && (ab[21] & 0x20) != 0;
}

/* The name with & before the first chKey in it; in another language it may not be there. */
static void MakeName(WCHAR *pszOut, UINT cchOut, const WCHAR *pszName, WCHAR chKey)
{
    WCHAR szKey[2];
    const WCHAR *pszKey;
    UINT cch = 0;

    szKey[0] = chKey;
    szKey[1] = L'\0';
    pszKey = chKey != L'\0' ? StrStrIW(pszName, szKey) : NULL;

    for (; *pszName != L'\0' && cch + 2 < cchOut; pszName++)
    {
        /* One that is part of the name is written twice. */
        if (pszName == pszKey || *pszName == L'&')
            pszOut[cch++] = L'&';
        pszOut[cch++] = *pszName;
    }

    pszOut[cch] = L'\0';
}

/* Windows has a name for each of its own. One it has none for is named by its file, without the number. */
static void GetShownName(const WCHAR *pszPath, WCHAR *pszOut, UINT cchOut)
{
    const WCHAR *pszFile = PathFindFileNameW(pszPath);
    SHFILEINFOW sfi;

    if (SHGetFileInfoW(pszPath, 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME) && sfi.szDisplayName[0] != L'\0' &&
        StrCmpNIW(sfi.szDisplayName, pszFile, (int)(PathFindExtensionW(pszFile) - pszFile)) != 0)
    {
        Str_Copy(pszOut, cchOut, sfi.szDisplayName);
        return;
    }

    Str_Copy(pszOut, cchOut, WithoutNumber(pszPath));
    PathRemoveExtensionW(pszOut);
}

/* Finds out what the entry is called and does. */
static void Describe(const ENTRYLIST *pel, ENTRY *pe)
{
    const WCHAR *pszFile = WithoutNumber(pe->szPath);
    WCHAR szName[NAME_CCH];
    WCHAR szPlain[NAME_CCH];
    WCHAR chKey = L'\0';
    UINT i;

    pe->fAdmin = IsForAdmin(pe->szPath);

    if (pel->fTerminal && lstrcmpiW(pszFile, c_szPowerShell) == 0)
    {
        pe->nDo = DO_TERMINAL;
        Str_Copy(pe->szName, NAME_CCH, Str_Load(pe->fAdmin ? IDS_WINX_TERMINALADMIN : IDS_WINX_TERMINAL));
        return;
    }

    GetShownName(pe->szPath, szName, ARRAYSIZE(szName));

    for (i = 0; i < ARRAYSIZE(c_aKnown); i++)
    {
        if (lstrcmpiW(pszFile, c_aKnown[i].pszFile) != 0)
            continue;

        chKey = c_aKnown[i].chKey;
        pe->nDo = c_aKnown[i].nDo;
        pe->pszPage = c_aKnown[i].pszPage;

        if (c_aKnown[i].idsNew != 0 && g_sysint.HasAppHost())
        {
            chKey = c_aKnown[i].chNew;
            Str_Copy(szName, ARRAYSIZE(szName), Str_Load(c_aKnown[i].idsNew));
        }
    }

    /* If the program that opens is ours, so is its name. */
    if (pe->nDo == DO_FILEMANAGER && !g_settings.fFoldersInExplorer)
        Str_Copy(szName, ARRAYSIZE(szName), Str_Load(IDS_WINX_FILEMANAGER));

    if (pe->fAdmin)
    {
        Str_Copy(szPlain, ARRAYSIZE(szPlain), szName);
        wnsprintfW(szName, ARRAYSIZE(szName), Str_Load(IDS_WINX_ADMIN), szPlain);
        MakeName(pe->szName, NAME_CCH, szName, L'\0');
        i = (UINT)lstrlenW(pe->szName);

        /* "(Admin)" is at the end, and has the letter. */
        while (i > 0 && pe->szName[i] != L'(')
            i--;
        if (pe->szName[i] == L'(' && (UINT)lstrlenW(pe->szName) + 1 < NAME_CCH)
        {
            MoveMemory(&pe->szName[i + 2], &pe->szName[i + 1], (lstrlenW(&pe->szName[i + 1]) + 1) * sizeof(WCHAR));
            pe->szName[i + 1] = L'&';
        }
        return;
    }

    MakeName(pe->szName, NAME_CCH, szName, chKey);
}

/* Windows shows one of the two prompts, and Mobility Center only where there is a battery. */
static BOOL IsShown(const ENTRYLIST *pel, const ENTRY *pe)
{
    const WCHAR *pszFile = WithoutNumber(pe->szPath);
    SYSTEM_POWER_STATUS sps;

    if (lstrcmpiW(pszFile, c_szPrompt) == 0)
        return !pel->fPowerShell;

    if (lstrcmpiW(pszFile, c_szMobility) == 0)
        return GetSystemPowerStatus(&sps) && !(sps.BatteryFlag & 0x80);

    return TRUE;
}

static void ReadEntries(ENTRYLIST *pel)
{
    UINT i;

    ReadFolder(pel, GetFolder(), TRUE);
    pel->fTerminal = GetFileAttributesW(s_szTerminal) != INVALID_FILE_ATTRIBUTES;

    for (i = 0; i < pel->c; i++)
    {
        if (lstrcmpiW(WithoutNumber(pel->aEntries[i].szPath), c_szPowerShell) == 0)
            pel->fPowerShell = TRUE;
    }

    for (i = 0; i < pel->c; i++)
        Describe(pel, &pel->aEntries[i]);
}

/* ---- The menu ---- */

static void AddLeaving(HMENU hMenu)
{
    HMENU hSub = CreatePopupMenu();
    WCHAR szName[NAME_CCH];
    UINT i;

    if (hSub == NULL)
        return;

    for (i = 0; i < ARRAYSIZE(c_aLeave); i++)
    {
        if (!g_sysint.CanLeaveWindows(c_aLeave[i].nHow))
            continue;

        MakeName(szName, ARRAYSIZE(szName), Str_Load(c_aLeave[i].ids), c_aLeave[i].chKey);
        AppendMenuW(hSub, MF_STRING, (UINT_PTR)(ID_LEAVE + c_aLeave[i].nHow), szName);
    }

    if (GetMenuItemCount(hSub) <= 0 ||
        !AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hSub, Str_Load(IDS_WINX_LEAVE)))
        DestroyMenu(hSub);
}

/* A line goes between two folders. The last one has the ways to leave Windows at its top. */
static HMENU MakeMenu(const ENTRYLIST *pel)
{
    HMENU hMenu = CreatePopupMenu();
    WCHAR szFolder[MAX_PATH] = L"";
    WCHAR szLast[MAX_PATH] = L"";
    BOOL fLeaving = FALSE;
    UINT i;

    if (hMenu == NULL)
        return NULL;

    if (pel->c > 0)
    {
        Str_Copy(szLast, ARRAYSIZE(szLast), pel->aEntries[pel->c - 1].szPath);
        PathRemoveFileSpecW(szLast);
    }

    for (i = 0; i < pel->c; i++)
    {
        WCHAR szThis[MAX_PATH];

        if (!IsShown(pel, &pel->aEntries[i]))
            continue;

        Str_Copy(szThis, ARRAYSIZE(szThis), pel->aEntries[i].szPath);
        PathRemoveFileSpecW(szThis);

        if (lstrcmpiW(szThis, szFolder) != 0)
        {
            if (szFolder[0] != L'\0')
                AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            Str_Copy(szFolder, ARRAYSIZE(szFolder), szThis);

            if (lstrcmpiW(szThis, szLast) == 0)
            {
                AddLeaving(hMenu);
                fLeaving = TRUE;
            }
        }

        AppendMenuW(hMenu, MF_STRING, ID_FIRST + i, pel->aEntries[i].szName);
    }

    /* An empty folder still leaves the user a way out. */
    if (!fLeaving)
        AddLeaving(hMenu);

    return hMenu;
}

/* The owner is for the question Windows may ask before a program runs as administrator. */
static void Do(HWND hwndOwner, const ENTRY *pe)
{
    switch (pe->nDo)
    {
    case DO_START:       g_sysint.Launch(hwndOwner, pe->szPath, pe->fAdmin);  break;
    case DO_TERMINAL:
        /* Installed, it may still not start. The shortcut is PowerShell's, and that always does. */
        if (!g_sysint.TryLaunch(hwndOwner, s_szTerminal, pe->fAdmin))
            g_sysint.Launch(hwndOwner, pe->szPath, pe->fAdmin);
        break;

    case DO_SETTINGS:    g_sysint.OpenApp(pe->pszPage);                       break;
    case DO_RUN:         g_sysint.ShowRunDialog(NULL);                        break;
    case DO_FILEMANAGER: Items_OpenFolders(g_hwndFrame);                      break;
    case DO_DESKTOP:
        if (!Desktop_Show())
            g_sysint.SwitchTo(g_hwndFrame);
        break;

    case DO_FIND:
        g_sysint.SwitchTo(g_hwndFrame);

        /* Later: coming to the front, the frame first gives the keyboard back to where it was. */
        if (IsWindowEnabled(g_hwndFrame))
            PostMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_FIND, 0);
        break;
    }
}

/*
 * A window with nothing to see that the menu belongs to. With the frame
 * in that place, all of PMShell would come to the front with the menu.
 */
static HWND MakeOwner(void)
{
    return CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", Str_Load(IDS_WINX_NAME), WS_POPUP | WS_VISIBLE,
        0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
}

/* Returns the id that was chosen, or 0. */
static UINT Ask(HWND hwndOwner, HMENU hMenu)
{
    RECT rc;
    UINT id;

    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &rc, 0))
        SetRectEmpty(&rc);

    SetForegroundWindow(hwndOwner);

    /* The letters are underlined, and the first entry is chosen: it was opened from the keyboard. */
    SendMessageW(hwndOwner, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEACCEL), 0);
    PostMessageW(hwndOwner, WM_KEYDOWN, VK_DOWN, 0);

    s_fOpen = TRUE;
    id = (UINT)TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_BOTTOMALIGN,
        rc.left, rc.bottom, 0, hwndOwner, NULL);
    s_fOpen = FALSE;

    /* Without a message after it, the next menu of this window may close at once. */
    PostMessageW(hwndOwner, WM_NULL, 0, 0);
    return id;
}

/* If nothing has come to the front, the user goes back to the window they were in. */
static void GoBack(HWND hwndOwner, HWND hwndBefore, HWND hwndActive)
{
    /* One of ours: this does not depend on what Windows takes to be in front. */
    if (hwndBefore == NULL || hwndBefore == hwndActive)
    {
        if (GetActiveWindow() == hwndOwner && IsWindow(hwndActive))
            SetActiveWindow(hwndActive);
    }
    else if (GetForegroundWindow() == hwndOwner && IsWindow(hwndBefore))
        SetForegroundWindow(hwndBefore);
}

void WinX_Show(void)
{
    HWND hwndBefore = GetForegroundWindow();
    HWND hwndActive = GetActiveWindow();
    HWND hwndOwner;
    ENTRYLIST *pel;
    HMENU hMenu;
    UINT id = 0;

    if (s_fOpen)
    {
        EndMenu();
        return;
    }

    pel = (ENTRYLIST *)Mem_Alloc(sizeof(*pel));
    if (pel == NULL)
        return;

    ReadEntries(pel);
    hMenu = MakeMenu(pel);
    hwndOwner = MakeOwner();

    if (hMenu != NULL && hwndOwner != NULL)
        id = Ask(hwndOwner, hMenu);

    /* While our window is still in front: only then may what starts come there. */
    if (id > ID_LEAVE)
        ExitWin_Leave(NULL, (int)(id - ID_LEAVE));
    else if (id >= ID_FIRST && id - ID_FIRST < pel->c)
        Do(hwndOwner, &pel->aEntries[id - ID_FIRST]);

    if (hwndOwner != NULL)
    {
        GoBack(hwndOwner, hwndBefore, hwndActive);
        DestroyWindow(hwndOwner);
    }

    if (hMenu != NULL)
        DestroyMenu(hMenu);
    Mem_Free(pel);
}
