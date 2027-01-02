/*
 * SETTINGS.C
 *   What PMShell remembers between runs, in PMSHELL.INI.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "settings.h"
#include "desks.h"
#include "grouporder.h"
#include "model.h"
#include "util.h"

PMSETTINGS g_settings;

static WCHAR s_szIniFile[MAX_PATH];

/* A settings file larger than this is not ours to rewrite. */
#define SETTINGS_FILE_MAX   (1024 * 1024)

#define VALUE_CCH       64
#define WINDOW_LEAST    40

static const WCHAR c_szSettings[] = L"Settings";
static const WCHAR c_szGroups[]   = L"Groups";
static const WCHAR c_szVisits[]   = L"Visits";
static const WCHAR c_szSeparateIsOurs[] = L"SeparateProcessIsOurs";
static const WCHAR c_szLastLook[] = L"UpdateLastLook";
static const WCHAR c_szInstalled[] = L"UpdateInstalled";
static const WCHAR c_szPathFolder[] = L"PathFolder";
static const WCHAR c_szStands[] = L"UpdateStands";
static const WCHAR c_szPlaces[]   = L"Places";
static const WCHAR c_szNumbers[] = L"NumberKeys";
static const WCHAR c_szItemOrder[] = L"ItemOrder";
static const WCHAR c_szItems[]    = L"Items in %s";
static const WCHAR c_szOpened[]   = L"Opened";
static const WCHAR c_szIcons[]    = L"GroupIcons";
static const WCHAR c_szColors[]   = L"GroupColors";
static const WCHAR c_szKept[]     = L"SavedGroups";
static const WCHAR c_szWorkspaces[] = L"Workspaces";
static const WCHAR c_szActive[]   = L"ActiveGroup";
static const WCHAR c_szWindows[] = L"GroupWindows";

/* The group of Programs itself has no folder name; this stands for it. */
static const WCHAR c_szMainKey[]  = L"*";

/* The sections of the workspace that is used: those of the first one have the plain names. */
#define SECTION_CCH     32

static UINT  s_nWorkspace = WORKSPACE_DEFAULT;
static WCHAR s_szStates[SECTION_CCH]   = L"Groups";
static WCHAR s_szPlacesIn[SECTION_CCH] = L"Places";
static WCHAR s_szWindowsIn[SECTION_CCH] = L"GroupWindows";

static BOOL WriteInt(const WCHAR *pszSection, const WCHAR *pszKey, int nValue)
{
    WCHAR szValue[16];

    wnsprintfW(szValue, ARRAYSIZE(szValue), L"%d", nValue);

    /* Without a file name Windows would write into its own win.ini. */
    return s_szIniFile[0] != L'\0' && WritePrivateProfileStringW(pszSection, pszKey, szValue, s_szIniFile);
}

static int ReadInt(const WCHAR *pszSection, const WCHAR *pszKey, int nDefault)
{
    return (int)GetPrivateProfileIntW(pszSection, pszKey, nDefault, s_szIniFile);
}

/* "FFE0B2": red, green, blue. Whatever else is written there is no colour. */
static COLORREF ReadColor(const WCHAR *pszSection, const WCHAR *pszKey)
{
    WCHAR szValue[16];
    DWORD dw = 0;
    int i;

    if (GetPrivateProfileStringW(pszSection, pszKey, L"", szValue, ARRAYSIZE(szValue), s_szIniFile) != 6)
        return CLR_DEFAULT;

    for (i = 0; i < 6; i++)
    {
        WCHAR ch = szValue[i];

        if (ch >= L'0' && ch <= L'9')
            dw = dw << 4 | (DWORD)(ch - L'0');
        else if ((ch | 0x20) >= L'a' && (ch | 0x20) <= L'f')
            dw = dw << 4 | (DWORD)((ch | 0x20) - L'a' + 10);
        else
            return CLR_DEFAULT;
    }
    return RGB((dw >> 16) & 0xFF, (dw >> 8) & 0xFF, dw & 0xFF);
}

/* CLR_DEFAULT is not written down. */
static void WriteColor(const WCHAR *pszSection, const WCHAR *pszKey, COLORREF cr)
{
    WCHAR szValue[16];

    wnsprintfW(szValue, ARRAYSIZE(szValue), L"%02X%02X%02X", GetRValue(cr), GetGValue(cr), GetBValue(cr));
    if (s_szIniFile[0] != L'\0')
        WritePrivateProfileStringW(pszSection, pszKey, cr != CLR_DEFAULT ? szValue : NULL, s_szIniFile);
}

static const WCHAR *GroupKey(const WCHAR *pszRel)
{
    static WCHAR s_aszKeys[2][MAX_PATH + 8];
    static UINT s_iNext;
    WCHAR *pszKey = s_aszKeys[s_iNext];
    UINT i, c = 0;

    if (pszRel[0] == L'\0')
        return c_szMainKey;
    if (StrChrW(pszRel, L'=') == NULL && pszRel[0] != L'[' && pszRel[0] != L';')
        return pszRel;

    /* A folder may have these in its name, and in a line of the file they mean something. */
    s_iNext = (s_iNext + 1) % ARRAYSIZE(s_aszKeys);
    for (i = 0; pszRel[i] != L'\0' && c + 4 < ARRAYSIZE(s_aszKeys[0]); i++)
    {
        if (pszRel[i] == L'=' || (i == 0 && (pszRel[i] == L'[' || pszRel[i] == L';')))
            c += (UINT)wnsprintfW(pszKey + c, 4, L"%%%02X", pszRel[i]);
        else
            pszKey[c++] = pszRel[i];
    }
    pszKey[c] = L'\0';
    return pszKey;
}

/* The two bytes a Unicode text file starts with. */
static const BYTE c_abUnicodeMark[] = { 0xFF, 0xFE };

/* Writes text that is in the old 8-bit code page back as Unicode. */
static void RewriteAsUnicode(HANDLE hFile, DWORD cbFile)
{
    char *pchOld = Mem_Alloc(cbFile);
    WCHAR *pszNew = Mem_Alloc((SIZE_T)cbFile * sizeof(WCHAR));
    DWORD cbDone, cbNew;
    int cch;

    if (pchOld != NULL && pszNew != NULL &&
        SetFilePointer(hFile, 0, NULL, FILE_BEGIN) == 0 &&
        ReadFile(hFile, pchOld, cbFile, &cbDone, NULL) && cbDone == cbFile)
    {
        cch = MultiByteToWideChar(CP_ACP, 0, pchOld, (int)cbFile, pszNew, (int)cbFile);

        cbNew = sizeof(c_abUnicodeMark) + (DWORD)cch * sizeof(WCHAR);

        /* The room for it first: on a full disk the old text stays as it was. */
        if (cch > 0 && SetFilePointer(hFile, (LONG)cbNew, NULL, FILE_BEGIN) == cbNew && SetEndOfFile(hFile))
        {
            SetFilePointer(hFile, 0, NULL, FILE_BEGIN);
            WriteFile(hFile, c_abUnicodeMark, sizeof(c_abUnicodeMark), &cbDone, NULL);
            WriteFile(hFile, pszNew, (DWORD)cch * sizeof(WCHAR), &cbDone, NULL);
        }
    }

    Mem_Free(pchOld);
    Mem_Free(pszNew);
}

/*
 * Windows keeps a settings file in the old 8-bit code page unless the
 * file already starts as Unicode. Group names are folder names and can
 * hold any letter, so a new file is started with the Unicode mark, and
 * a file from before this was done is written over as Unicode once.
 */
static void EnsureUnicodeFile(const WCHAR *pszFile)
{
    BYTE abStart[sizeof(c_abUnicodeMark)];
    DWORD cbFile, cbDone;
    HANDLE hFile = CreateFileW(pszFile, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, NULL);

    if (hFile == INVALID_HANDLE_VALUE)
        return;

    cbFile = GetFileSize(hFile, NULL);

    if (cbFile == 0)
        WriteFile(hFile, c_abUnicodeMark, sizeof(c_abUnicodeMark), &cbDone, NULL);
    else if (cbFile != INVALID_FILE_SIZE && cbFile < SETTINGS_FILE_MAX &&
        ReadFile(hFile, abStart, sizeof(abStart), &cbDone, NULL) &&
        (cbDone != sizeof(abStart) || abStart[0] != c_abUnicodeMark[0] || abStart[1] != c_abUnicodeMark[1]))
        RewriteAsUnicode(hFile, cbFile);

    CloseHandle(hFile);
}

void Settings_SetFile(const WCHAR *pszFile)
{
    Str_Copy(s_szIniFile, ARRAYSIZE(s_szIniFile), pszFile);
}

void Settings_Load(void)
{
    WCHAR szDir[MAX_PATH];
    WCHAR szFile[MAX_PATH];
    RECT *prc = &g_settings.wpFrame.rcNormalPosition;
    int nGroups;

    /* The user's own file, unless Settings_SetFile named another. */
    if (s_szIniFile[0] == L'\0' &&
        SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT, szDir)))
    {
        /* Cut short, it would be another file. Without one the user is told that nothing can be saved. */
        if (Path_Join(szFile, ARRAYSIZE(szFile), szDir, L"PMShell\\pmshell.ini"))
        {
            Path_Join(s_szIniFile, ARRAYSIZE(s_szIniFile), szDir, L"PMShell");
            CreateDirectoryW(s_szIniFile, NULL);
            Str_Copy(s_szIniFile, ARRAYSIZE(s_szIniFile), szFile);
        }
    }

    if (s_szIniFile[0] != L'\0')
        EnsureUnicodeFile(s_szIniFile);

    g_settings.fMinOnRun = ReadInt(c_szSettings, L"MinimizeOnUse", FALSE);
    g_settings.fSaveOnExit = ReadInt(c_szSettings, L"SaveOnExit", TRUE);
    /* Who did not want the windows remembered had the groups as they were saved. */
    g_settings.nStartGroups = ReadInt(c_szSettings, L"GroupsAtStart",
        g_settings.fSaveOnExit ? STARTGROUPS_LAST : STARTGROUPS_SAVED);
    if (g_settings.nStartGroups < STARTGROUPS_LAST || g_settings.nStartGroups >= STARTGROUPS_COUNT)
        g_settings.nStartGroups = STARTGROUPS_LAST;
    g_settings.nWinKey = ReadInt(c_szSettings, L"WindowsKey", WINKEY_NOTHING);
    if (g_settings.nWinKey < WINKEY_NOTHING || g_settings.nWinKey > WINKEY_FIND)
        g_settings.nWinKey = WINKEY_NOTHING;
    g_settings.nNetworkOpens = ReadInt(c_szSettings, L"NetworkOpens", NETWORKOPENS_LIST);
    if (g_settings.nNetworkOpens < NETWORKOPENS_LIST || g_settings.nNetworkOpens > NETWORKOPENS_MENU)
        g_settings.nNetworkOpens = NETWORKOPENS_LIST;
    g_settings.nVolumeOpens = ReadInt(c_szSettings, L"VolumeOpens", VOLUMEOPENS_MIXER);
    if (g_settings.nVolumeOpens < VOLUMEOPENS_MIXER || g_settings.nVolumeOpens >= VOLUMEOPENS_COUNT)
        g_settings.nVolumeOpens = VOLUMEOPENS_MIXER;
    g_settings.nAltTab = ReadInt(c_szSettings, L"AltTab", ALTTAB_WINDOWS);
    if (g_settings.nAltTab < ALTTAB_WINDOWS || g_settings.nAltTab >= ALTTAB_COUNT)
        g_settings.nAltTab = ALTTAB_WINDOWS;
    g_settings.nExitLook = ReadInt(c_szSettings, L"ExitLook", EXITLOOK_LIST);
    if (g_settings.nExitLook < EXITLOOK_LIST || g_settings.nExitLook >= EXITLOOK_COUNT)
        g_settings.nExitLook = EXITLOOK_LIST;
    g_settings.nFindIn = ReadInt(c_szSettings, L"FindLooksIn", FINDIN_ALL);
    if (g_settings.nFindIn < FINDIN_ALL || g_settings.nFindIn >= FINDIN_COUNT)
        g_settings.nFindIn = FINDIN_ALL;
    /* On the older versions Windows+Ctrl with the arrows is what programs for the blind use, for Mastodon and others. */
    g_settings.nDeskKeys = ReadInt(c_szSettings, L"DesktopKeys",
        Windows_IsAtLeast(10, 0) ? DESKKEYS_WINCTRL : DESKKEYS_WINCTRLALT);
    if (g_settings.nDeskKeys < DESKKEYS_NONE || g_settings.nDeskKeys >= DESKKEYS_COUNT)
        g_settings.nDeskKeys = DESKKEYS_NONE;
    g_settings.nDesksMost = max(1, min(ReadInt(c_szSettings, L"MostDesktops", DESKS_MAX), DESKS_MAX));
    g_settings.fNoteSound = ReadInt(c_szSettings, L"NotificationSound", TRUE);
    g_settings.fWorkspaces = ReadInt(c_szSettings, L"UseWorkspaces", FALSE);
    g_settings.fApps = ReadInt(c_szSettings, L"WindowsApps", FALSE);
    g_settings.fBackgroundApps = ReadInt(c_szSettings, L"BackgroundApps", FALSE);
    g_settings.fOwnWindows = ReadInt(c_szSettings, L"OwnWindows", TRUE);
    g_settings.fAdmin = ReadInt(c_szSettings, L"AlwaysAdministrator", FALSE);
    g_settings.fFoldersInExplorer = ReadInt(c_szSettings, L"FoldersInExplorer", FALSE);
    GetPrivateProfileStringW(c_szSettings, L"FileManagerFolder", L"", g_settings.szStartFolder,
        ARRAYSIZE(g_settings.szStartFolder), s_szIniFile);
    g_settings.nExplorerStart = ReadInt(c_szSettings, L"ExplorerStart", EXPLORER_THISPC);
    if (g_settings.nExplorerStart < EXPLORER_THISPC || g_settings.nExplorerStart > EXPLORER_FOLDER ||
        (g_settings.nExplorerStart == EXPLORER_FOLDER && g_settings.szStartFolder[0] == L'\0'))
        g_settings.nExplorerStart = EXPLORER_THISPC;
    g_settings.nFileManagerStart = ReadInt(c_szSettings, L"FileManagerStart", FILEMAN_DRIVES);
    if (g_settings.nFileManagerStart < FILEMAN_DRIVES || g_settings.nFileManagerStart > FILEMAN_FOLDER ||
        (g_settings.nFileManagerStart == FILEMAN_FOLDER && g_settings.szStartFolder[0] == L'\0'))
        g_settings.nFileManagerStart = FILEMAN_DRIVES;
    g_settings.nNoteMinutes = max(0, ReadInt(c_szSettings, L"NotificationMinutes", 0));
    g_settings.nUpdateHours = max(0, ReadInt(c_szSettings, L"UpdateHours", UPDATEHOURS_DEFAULT));
    g_settings.nGroupOrder = ReadInt(c_szSettings, L"GroupOrder", GROUPS_BYNAME);
    if (g_settings.nGroupOrder != GROUPS_BYVISITS && g_settings.nGroupOrder != GROUPS_BYHAND)
        g_settings.nGroupOrder = GROUPS_BYNAME;
    /* Up to 0.8.1 nine were shown at first, and that number was written down for everybody. */
    nGroups = ReadInt(c_szSettings, L"GroupsOnMenu", MENUGROUPS_DEFAULT);
    nGroups = ReadInt(c_szSettings, L"GroupsShown", nGroups == 9 ? MENUGROUPS_DEFAULT : nGroups);
    g_settings.nMenuGroups = min(max(0, nGroups), MENUGROUPS_MAX);

    g_settings.nIconSize = ReadInt(c_szSettings, L"IconSize", ICONSIZE_NORMAL);
    if (g_settings.nIconSize < ICONSIZE_SMALL || g_settings.nIconSize >= ICONSIZE_COUNT)
        g_settings.nIconSize = ICONSIZE_NORMAL;
    g_settings.nBackdrop = ReadInt(c_szSettings, L"Background", BACKDROP_PLAIN);
    if (g_settings.nBackdrop < BACKDROP_PLAIN || g_settings.nBackdrop >= BACKDROP_COUNT)
        g_settings.nBackdrop = BACKDROP_PLAIN;
    g_settings.crBackdrop = ReadColor(c_szSettings, L"BackgroundColor");
    GetPrivateProfileStringW(c_szSettings, L"BackgroundPicture", L"", g_settings.szBackPicture,
        ARRAYSIZE(g_settings.szBackPicture), s_szIniFile);

    prc->left = ReadInt(c_szSettings, L"Left", 0);
    prc->top = ReadInt(c_szSettings, L"Top", 0);
    prc->right = ReadInt(c_szSettings, L"Right", 0);
    prc->bottom = ReadInt(c_szSettings, L"Bottom", 0);

    g_settings.wpFrame.length = sizeof(WINDOWPLACEMENT);
    g_settings.wpFrame.showCmd = ReadInt(c_szSettings, L"Maximized", FALSE) ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
    g_settings.fHavePlacement = (prc->right > prc->left && prc->bottom > prc->top);
}

/* A file that takes one line takes the rest. */
BOOL Settings_SaveOptions(void)
{
    WriteColor(c_szSettings, L"BackgroundColor", g_settings.crBackdrop);
    return WriteInt(c_szSettings, L"MinimizeOnUse", g_settings.fMinOnRun) &&
        WriteInt(c_szSettings, L"SaveOnExit", g_settings.fSaveOnExit) &&
        WriteInt(c_szSettings, L"GroupsAtStart", g_settings.nStartGroups) &&
        WriteInt(c_szSettings, L"WindowsKey", g_settings.nWinKey) &&
        WriteInt(c_szSettings, L"NetworkOpens", g_settings.nNetworkOpens) &&
        WriteInt(c_szSettings, L"VolumeOpens", g_settings.nVolumeOpens) &&
        WriteInt(c_szSettings, L"NotificationSound", g_settings.fNoteSound) &&
        WriteInt(c_szSettings, L"AltTab", g_settings.nAltTab) &&
        WriteInt(c_szSettings, L"ExitLook", g_settings.nExitLook) &&
        WriteInt(c_szSettings, L"FindLooksIn", g_settings.nFindIn) &&
        WriteInt(c_szSettings, L"DesktopKeys", g_settings.nDeskKeys) &&
        WriteInt(c_szSettings, L"MostDesktops", g_settings.nDesksMost) &&
        WriteInt(c_szSettings, L"UseWorkspaces", g_settings.fWorkspaces) &&
        WriteInt(c_szSettings, L"WindowsApps", g_settings.fApps) &&
        WriteInt(c_szSettings, L"BackgroundApps", g_settings.fBackgroundApps) &&
        WriteInt(c_szSettings, L"OwnWindows", g_settings.fOwnWindows) &&
        WriteInt(c_szSettings, L"AlwaysAdministrator", g_settings.fAdmin) &&
        WriteInt(c_szSettings, L"FoldersInExplorer", g_settings.fFoldersInExplorer) &&
        WriteInt(c_szSettings, L"ExplorerStart", g_settings.nExplorerStart) &&
        WriteInt(c_szSettings, L"FileManagerStart", g_settings.nFileManagerStart) &&
        WritePrivateProfileStringW(c_szSettings, L"FileManagerFolder", g_settings.szStartFolder, s_szIniFile) &&
        WriteInt(c_szSettings, L"NotificationMinutes", g_settings.nNoteMinutes) &&
        WriteInt(c_szSettings, L"UpdateHours", g_settings.nUpdateHours) &&
        WriteInt(c_szSettings, L"GroupOrder", g_settings.nGroupOrder) &&
        WriteInt(c_szSettings, L"GroupsShown", g_settings.nMenuGroups) &&
        WriteInt(c_szSettings, L"IconSize", g_settings.nIconSize) &&
        WriteInt(c_szSettings, L"Background", g_settings.nBackdrop) &&
        WritePrivateProfileStringW(c_szSettings, L"BackgroundPicture", g_settings.szBackPicture, s_szIniFile);
}

const WCHAR *Settings_GetFile(void)
{
    return s_szIniFile;
}

void Settings_TellNotSaved(HWND hwndOwner)
{
    Msg_Show(hwndOwner, IDS_SAVEFAIL, s_szIniFile, NULL, MB_OK | MB_ICONERROR);
}

BOOL Settings_SaveFramePlacement(HWND hwndFrame)
{
    WINDOWPLACEMENT wp;

    wp.length = sizeof(wp);
    if (!GetWindowPlacement(hwndFrame, &wp))
        return FALSE;

    WriteInt(c_szSettings, L"Left", wp.rcNormalPosition.left);
    WriteInt(c_szSettings, L"Top", wp.rcNormalPosition.top);
    WriteInt(c_szSettings, L"Right", wp.rcNormalPosition.right);
    WriteInt(c_szSettings, L"Bottom", wp.rcNormalPosition.bottom);
    return WriteInt(c_szSettings, L"Maximized", IsZoomed(hwndFrame));
}

int Settings_GetGroupState(const WCHAR *pszRel)
{
    /* Until the user says otherwise the first group is open, the rest are icons. */
    int nDefault = (pszRel[0] == L'\0') ? GS_NORMAL : GS_MINIMIZED;
    int nState = ReadInt(s_szStates, GroupKey(pszRel), nDefault);

    return (nState >= GS_MINIMIZED && nState <= GS_MAXIMIZED) ? nState : nDefault;
}

void Settings_ClearGroupStates(void)
{
    /* Of a workspace with a name they also say which groups it has. */
    if (s_nWorkspace == WORKSPACE_DEFAULT)
        WritePrivateProfileStringW(c_szGroups, NULL, NULL, s_szIniFile);
}

void Settings_SetGroupState(const WCHAR *pszRel, int nState)
{
    WriteInt(s_szStates, GroupKey(pszRel), nState);
}

/* 0 is not written down. */
static void WriteCount(const WCHAR *pszSection, const WCHAR *pszRel, UINT c)
{
    if (c != 0)
        WriteInt(pszSection, GroupKey(pszRel), (int)c);
    else
        WritePrivateProfileStringW(pszSection, GroupKey(pszRel), NULL, s_szIniFile);
}

static UINT ReadCount(const WCHAR *pszSection, const WCHAR *pszRel)
{
    return (UINT)max(0, ReadInt(pszSection, GroupKey(pszRel), 0));
}

void Settings_GetNumberKey(UINT nKey, WCHAR *pszPath, UINT cchPath)
{
    WCHAR szKey[16];

    wnsprintfW(szKey, ARRAYSIZE(szKey), L"%u", nKey);
    GetPrivateProfileStringW(c_szNumbers, szKey, L"", pszPath, cchPath, s_szIniFile);
}

void Settings_SetNumberKey(UINT nKey, const WCHAR *pszPath)
{
    WCHAR szKey[16];

    wnsprintfW(szKey, ARRAYSIZE(szKey), L"%u", nKey);
    WritePrivateProfileStringW(c_szNumbers, szKey, pszPath, s_szIniFile);
}

UINT Settings_GetVisits(const WCHAR *pszRel)
{
    return ReadCount(c_szVisits, pszRel);
}

void Settings_SetVisits(const WCHAR *pszRel, UINT cVisits)
{
    WriteCount(c_szVisits, pszRel, cVisits);
}

UINT Settings_GetPlace(const WCHAR *pszRel)
{
    return ReadCount(s_szPlacesIn, pszRel);
}

/*
 * A whole section in one go: each write by itself would write the whole
 * file again. pfnLine writes the value of a group, or returns FALSE.
 */
static void SaveSection(const WCHAR *pszSection, PMGROUP *const *ppGroups, UINT cGroups,
    BOOL (*pfnValue)(const PMGROUP *pg, UINT i, WCHAR *pszValue))
{
    UINT cchLine = MAX_PATH + VALUE_CCH;
    WCHAR *pszAll = Mem_Alloc((cGroups * cchLine + 2) * sizeof(WCHAR));
    WCHAR szValue[VALUE_CCH];
    UINT cch = 0;
    UINT i;

    if (pszAll == NULL || s_szIniFile[0] == L'\0')
    {
        Mem_Free(pszAll);
        return;
    }

    for (i = 0; i < cGroups; i++)
    {
        if (pfnValue(ppGroups[i], i, szValue))
            cch += (UINT)wnsprintfW(pszAll + cch, (int)cchLine, L"%s=%s", GroupKey(ppGroups[i]->pszRel), szValue) + 1;
    }
    pszAll[cch] = L'\0';
    pszAll[cch + 1] = L'\0';

    WritePrivateProfileSectionW(pszSection, pszAll, s_szIniFile);
    Mem_Free(pszAll);
}

static BOOL GetPlaceValue(const PMGROUP *pg, UINT i, WCHAR *pszValue)
{
    (void)pg;
    wnsprintfW(pszValue, VALUE_CCH, L"%u", i + 1);
    return TRUE;
}

void Settings_SavePlaces(PMGROUP *const *ppGroups, UINT cGroups)
{
    SaveSection(s_szPlacesIn, ppGroups, cGroups, GetPlaceValue);
}

static BOOL GetWindowValue(const PMGROUP *pg, UINT i, WCHAR *pszValue)
{
    (void)i;
    wnsprintfW(pszValue, VALUE_CCH, L"%d %d %d %d", pg->rcPlace.left, pg->rcPlace.top, pg->rcPlace.right, pg->rcPlace.bottom);
    return pg->fHasPlace;
}

void Settings_SaveWindows(PMGROUP *const *ppGroups, UINT cGroups)
{
    SaveSection(s_szWindowsIn, ppGroups, cGroups, GetWindowValue);
}

BOOL Settings_GetWindow(const WCHAR *pszRel, RECT *prc)
{
    WCHAR szValue[VALUE_CCH];
    const WCHAR *psz = szValue;
    LONG an[4];
    UINT i;

    if (GetPrivateProfileStringW(s_szWindowsIn, GroupKey(pszRel), L"", szValue, ARRAYSIZE(szValue), s_szIniFile) == 0)
        return FALSE;

    for (i = 0; i < ARRAYSIZE(an); i++)
    {
        if (psz == NULL)
            return FALSE;
        an[i] = StrToIntW(psz);
        psz = StrChrW(psz, L' ');
        if (psz != NULL)
            psz++;
    }

    /* Written by hand it may be anything; a window must be there to be seen. */
    SetRect(prc, max(0, an[0]), max(0, an[1]), an[2], an[3]);
    return prc->right - prc->left >= WINDOW_LEAST && prc->bottom - prc->top >= WINDOW_LEAST;
}

BOOL Settings_GetSeparateIsOurs(void)
{
    return ReadInt(c_szSettings, c_szSeparateIsOurs, FALSE);
}

void Settings_SetSeparateIsOurs(BOOL fOurs)
{
    WriteInt(c_szSettings, c_szSeparateIsOurs, fOurs);
}

void Settings_GetPathFolder(WCHAR *pszFolder, UINT cchFolder)
{
    GetPrivateProfileStringW(c_szSettings, c_szPathFolder, L"", pszFolder, cchFolder, s_szIniFile);
}

void Settings_SetPathFolder(const WCHAR *pszFolder)
{
    if (s_szIniFile[0] != L'\0')
        WritePrivateProfileStringW(c_szSettings, c_szPathFolder, pszFolder, s_szIniFile);
}

int Settings_GetLastLook(void)
{
    return ReadInt(c_szSettings, c_szLastLook, 0);
}

void Settings_SetLastLook(int nHour)
{
    WriteInt(c_szSettings, c_szLastLook, nHour);
}

void Settings_GetInstalled(const WCHAR *pszVersion, WCHAR *pszDigest, UINT cchDigest)
{
    WCHAR szValue[128];
    WCHAR *psz;

    GetPrivateProfileStringW(c_szSettings, c_szInstalled, L"", szValue, ARRAYSIZE(szValue), s_szIniFile);
    psz = StrChrW(szValue, L' ');
    if (psz != NULL)
        *psz++ = L'\0';
    Str_Copy(pszDigest, cchDigest, psz != NULL && lstrcmpiW(szValue, pszVersion) == 0 ? psz : L"");
}

BOOL Settings_GetStands(const WCHAR *pszVersion)
{
    WCHAR szValue[32];

    GetPrivateProfileStringW(c_szSettings, c_szStands, L"", szValue, ARRAYSIZE(szValue), s_szIniFile);
    return lstrcmpiW(szValue, pszVersion) == 0;
}

void Settings_SetStands(const WCHAR *pszVersion)
{
    if (s_szIniFile[0] != L'\0')
        WritePrivateProfileStringW(c_szSettings, c_szStands, pszVersion, s_szIniFile);
}

void Settings_SetInstalled(const WCHAR *pszVersion, const WCHAR *pszDigest)
{
    WCHAR szValue[128];

    wnsprintfW(szValue, ARRAYSIZE(szValue), L"%s %s", pszVersion, pszDigest);
    if (s_szIniFile[0] != L'\0')
        WritePrivateProfileStringW(c_szSettings, c_szInstalled, szValue, s_szIniFile);

    /* It may have the same number as this one. */
    Settings_SetStands(NULL);
}

/* ---- The items of a group ---- */

int Settings_GetItemOrder(const WCHAR *pszRel)
{
    return ReadInt(c_szItemOrder, GroupKey(pszRel), 0);
}

void Settings_SetItemOrder(const WCHAR *pszRel, int nOrder)
{
    WriteCount(c_szItemOrder, pszRel, (UINT)nOrder);
}

#define ITEMSECTION_CCH (MAX_PATH + 16)
#define SECTION_MOST    32767   /* characters; Windows reads no more of one */

static void GetItemSection(const WCHAR *pszRel, WCHAR *pszSection)
{
    wnsprintfW(pszSection, ITEMSECTION_CCH, c_szItems, GroupKey(pszRel));
}

static WCHAR *ReadSection(const WCHAR *pszSection)
{
    WCHAR *pszAll = Mem_Alloc(SECTION_MOST * sizeof(WCHAR));

    if (pszAll != NULL)
        GetPrivateProfileSectionW(pszSection, pszAll, SECTION_MOST, s_szIniFile);
    return pszAll;
}

WCHAR *Settings_ReadItemPlaces(const WCHAR *pszRel)
{
    WCHAR szSection[ITEMSECTION_CCH];

    GetItemSection(pszRel, szSection);
    return ReadSection(szSection);
}

void Settings_SaveItemPlaces(const WCHAR *pszRel, const PMITEM *pItems, UINT cItems)
{
    WCHAR szSection[ITEMSECTION_CCH];
    UINT cchLine = MAX_PATH + 16;
    WCHAR *pszAll = Mem_Alloc((cItems * cchLine + 2) * sizeof(WCHAR));
    UINT cch = 0;
    UINT i;

    if (pszAll == NULL || s_szIniFile[0] == L'\0')
    {
        Mem_Free(pszAll);
        return;
    }

    for (i = 0; i < cItems; i++)
    {
        if (!pItems[i].fPlace)
            cch += (UINT)wnsprintfW(pszAll + cch, (int)cchLine, L"%u=%s", i + 1, PathFindFileNameW(pItems[i].pszPath)) + 1;
    }

    /* The memory is zero to begin with, so the list has its end. */
    GetItemSection(pszRel, szSection);
    WritePrivateProfileSectionW(szSection, pszAll, s_szIniFile);
    Mem_Free(pszAll);
}

/* The name of the file, but for what would mean something else in front of the "=". No file name has a "/". */
static void GetItemKey(const WCHAR *pszPath, WCHAR *pszKey, UINT cchKey)
{
    WCHAR *pch;

    Str_Copy(pszKey, cchKey, PathFindFileNameW(pszPath));
    for (pch = pszKey; *pch != L'\0'; pch++)
    {
        if (*pch == L'=' || (pch == pszKey && (*pch == L'[' || *pch == L';')))
            *pch = L'/';
    }
}

UINT Settings_GetOpened(const WCHAR *pszPath)
{
    WCHAR szKey[MAX_PATH];

    GetItemKey(pszPath, szKey, ARRAYSIZE(szKey));
    return ReadCount(c_szOpened, szKey);
}

void Settings_SetOpened(const WCHAR *pszPath, UINT c)
{
    WCHAR szKey[MAX_PATH];

    GetItemKey(pszPath, szKey, ARRAYSIZE(szKey));
    if (szKey[0] != L'\0')
        WriteCount(c_szOpened, szKey, c);
}

/* ---- Workspaces ---- */

static void GetWorkspaceSection(const WCHAR *pszPlain, UINT n, WCHAR *pszSection)
{
    if (n == WORKSPACE_DEFAULT)
        Str_Copy(pszSection, SECTION_CCH, pszPlain);
    else
        wnsprintfW(pszSection, SECTION_CCH, L"%s %u", pszPlain, n);
}

BOOL Settings_GetFolder(WCHAR *pszOut)
{
    Str_Copy(pszOut, MAX_PATH, s_szIniFile);
    return pszOut[0] != L'\0' && PathRemoveFileSpecW(pszOut) && pszOut[0] != L'\0';
}

void Settings_GetGroupIcon(const WCHAR *pszRel, WCHAR *pszOut, UINT cchOut)
{
    GetPrivateProfileStringW(c_szIcons, GroupKey(pszRel), L"", pszOut, cchOut, s_szIniFile);
}

BOOL Settings_SetGroupIcon(const WCHAR *pszRel, const WCHAR *pszIcon)
{
    return WritePrivateProfileStringW(c_szIcons, GroupKey(pszRel), pszIcon, s_szIniFile);
}

COLORREF Settings_GetGroupColor(const WCHAR *pszRel)
{
    return ReadColor(c_szColors, GroupKey(pszRel));
}

void Settings_SetGroupColor(const WCHAR *pszRel, COLORREF cr)
{
    WriteColor(c_szColors, GroupKey(pszRel), cr);
}

void Settings_GetWorkspaceOrder(WCHAR *pszOut, UINT cchOut)
{
    GetPrivateProfileStringW(c_szWorkspaces, L"Order", L"", pszOut, cchOut, s_szIniFile);
}

void Settings_SetWorkspaceOrder(const WCHAR *pszOrder)
{
    WritePrivateProfileStringW(c_szWorkspaces, L"Order", pszOrder, s_szIniFile);
}

UINT Settings_GetWorkspace(void)
{
    return (UINT)ReadInt(c_szSettings, L"Workspace", WORKSPACE_DEFAULT);
}

void Settings_SetWorkspace(UINT n)
{
    WriteInt(c_szSettings, L"Workspace", (int)n);
}

void Settings_UseWorkspace(UINT n)
{
    s_nWorkspace = n;
    GetWorkspaceSection(c_szGroups, n, s_szStates);
    GetWorkspaceSection(c_szPlaces, n, s_szPlacesIn);
    GetWorkspaceSection(c_szWindows, n, s_szWindowsIn);
}

static void GetNumber(UINT n, WCHAR *pszOut)
{
    wnsprintfW(pszOut, 16, L"%u", n);
}

/* The group that was current when Save Settings Now was chosen. */
static void GetKeptNumber(UINT n, WCHAR *pszOut)
{
    wnsprintfW(pszOut, 16, L"Saved%u", n);
}

void Settings_GetWorkspaceName(UINT n, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szNumber[16];

    GetNumber(n, szNumber);
    GetPrivateProfileStringW(c_szWorkspaces, szNumber, L"", pszOut, cchOut, s_szIniFile);
}

void Settings_SetWorkspaceName(UINT n, const WCHAR *pszName)
{
    const WCHAR *const c_apszSections[] = { c_szGroups, c_szPlaces, c_szWindows, c_szKept };
    WCHAR szSection[SECTION_CCH];
    WCHAR szNumber[16];
    UINT i;

    GetNumber(n, szNumber);
    WritePrivateProfileStringW(c_szWorkspaces, szNumber, pszName, s_szIniFile);
    if (pszName != NULL)
        return;

    WritePrivateProfileStringW(c_szActive, szNumber, NULL, s_szIniFile);
    GetKeptNumber(n, szNumber);
    WritePrivateProfileStringW(c_szActive, szNumber, NULL, s_szIniFile);
    for (i = 0; i < ARRAYSIZE(c_apszSections); i++)
    {
        GetWorkspaceSection(c_apszSections[i], n, szSection);
        WritePrivateProfileStringW(szSection, NULL, NULL, s_szIniFile);
    }
}

BOOL Settings_IsInWorkspace(const WCHAR *pszRel)
{
    return ReadInt(s_szStates, GroupKey(pszRel), -1) != -1;
}

void Settings_LeaveWorkspace(const WCHAR *pszRel)
{
    WritePrivateProfileStringW(s_szStates, GroupKey(pszRel), NULL, s_szIniFile);
}

BOOL Settings_GetActiveGroup(WCHAR *pszRel, UINT cchRel)
{
    WCHAR szNumber[16];

    GetNumber(s_nWorkspace, szNumber);
    GetPrivateProfileStringW(c_szActive, szNumber, L"", pszRel, cchRel, s_szIniFile);
    if (pszRel[0] == L'\0')
        return FALSE;
    if (lstrcmpW(pszRel, c_szMainKey) == 0)
        pszRel[0] = L'\0';
    return TRUE;
}

void Settings_SetActiveGroup(const WCHAR *pszRel)
{
    WCHAR szNumber[16];

    GetNumber(s_nWorkspace, szNumber);
    WritePrivateProfileStringW(c_szActive, szNumber, GroupKey(pszRel), s_szIniFile);
}

/* ---- What Save Settings Now keeps ---- */

void Settings_KeepGroupStates(void)
{
    WCHAR szKept[SECTION_CCH];
    WCHAR szNumber[16];
    WCHAR szActive[MAX_PATH] = L"";
    WCHAR *pszAll = ReadSection(s_szStates);

    if (pszAll == NULL || pszAll[0] == L'\0')
    {
        Mem_Free(pszAll);
        return;
    }
    GetWorkspaceSection(c_szKept, s_nWorkspace, szKept);
    WritePrivateProfileSectionW(szKept, pszAll, s_szIniFile);
    Mem_Free(pszAll);

    Settings_GetActiveGroup(szActive, ARRAYSIZE(szActive));
    GetKeptNumber(s_nWorkspace, szNumber);
    WritePrivateProfileStringW(c_szActive, szNumber, GroupKey(szActive), s_szIniFile);
}

/* Which groups there are stays as it is: in a workspace with a name, that is the user's choice since then. */
static void ReturnStates(UINT n)
{
    WCHAR szKept[SECTION_CCH], szStates[SECTION_CCH];
    WCHAR szKeptNumber[16], szNumber[16];
    WCHAR szActive[MAX_PATH];
    WCHAR *pszNow, *pszNew, *psz, *pszValue;
    UINT cch = 0;

    GetWorkspaceSection(c_szKept, n, szKept);
    GetWorkspaceSection(c_szGroups, n, szStates);
    GetKeptNumber(n, szKeptNumber);
    GetNumber(n, szNumber);

    /* Written by the first Save Settings Now; until then the last states are all there is. */
    if (GetPrivateProfileStringW(c_szActive, szKeptNumber, L"", szActive, ARRAYSIZE(szActive), s_szIniFile) == 0)
        return;

    pszNow = ReadSection(szStates);
    pszNew = Mem_Alloc(2 * SECTION_MOST * sizeof(WCHAR));
    for (psz = pszNow; pszNow != NULL && pszNew != NULL && *psz != L'\0'; psz = pszValue + lstrlenW(pszValue) + 1)
    {
        pszValue = StrChrW(psz, L'=');
        if (pszValue == NULL)
        {
            pszValue = psz;
            continue;
        }
        *pszValue++ = L'\0';
        cch += (UINT)wnsprintfW(pszNew + cch, (int)(2 * SECTION_MOST - 1 - cch), L"%s=%d", psz,
            ReadInt(szKept, psz, GS_MINIMIZED)) + 1;
    }
    if (cch > 0)
    {
        WritePrivateProfileSectionW(szStates, pszNew, s_szIniFile);
        WritePrivateProfileStringW(c_szActive, szNumber, szActive, s_szIniFile);
    }
    Mem_Free(pszNew);
    Mem_Free(pszNow);
}

void Settings_ReturnGroupStates(void)
{
    UINT n;

    for (n = WORKSPACE_DEFAULT; n <= WORKSPACES_MAX; n++)
        ReturnStates(n);
}

/* ---- A group has another name, or is gone ---- */

/* With NULL for the new name it is only taken away. */
static void MoveValue(const WCHAR *pszSection, const WCHAR *pszRel, const WCHAR *pszNewRel)
{
    WCHAR szValue[MAX_PATH + 16];       /* the picture of a group may be the path of a file */

    if (GetPrivateProfileStringW(pszSection, GroupKey(pszRel), L"", szValue, ARRAYSIZE(szValue), s_szIniFile) == 0)
        return;

    /* The old one first: only the capitals may be new. */
    WritePrivateProfileStringW(pszSection, GroupKey(pszRel), NULL, s_szIniFile);
    if (pszNewRel != NULL)
        WritePrivateProfileStringW(pszSection, GroupKey(pszNewRel), szValue, s_szIniFile);
}

static void MoveItemPlaces(const WCHAR *pszRel, const WCHAR *pszNewRel)
{
    WCHAR szSection[ITEMSECTION_CCH];
    WCHAR *pszAll = Settings_ReadItemPlaces(pszRel);

    if (pszAll != NULL && pszAll[0] != L'\0')
    {
        GetItemSection(pszRel, szSection);
        WritePrivateProfileStringW(szSection, NULL, NULL, s_szIniFile);
        if (pszNewRel != NULL)
        {
            GetItemSection(pszNewRel, szSection);
            WritePrivateProfileSectionW(szSection, pszAll, s_szIniFile);
        }
    }
    Mem_Free(pszAll);
}

void Settings_RenameGroup(const WCHAR *pszRel, const WCHAR *pszNewRel)
{
    WCHAR szSection[SECTION_CCH];
    WCHAR szName[WORKSPACE_CCH];
    UINT n;

    /* Also if the group is in another order now: the user's own is kept beside it. */
    MoveItemPlaces(pszRel, pszNewRel);
    MoveValue(c_szItemOrder, pszRel, pszNewRel);
    MoveValue(c_szVisits, pszRel, pszNewRel);
    MoveValue(c_szIcons, pszRel, pszNewRel);
    MoveValue(c_szColors, pszRel, pszNewRel);
    MoveValue(c_szPlaces, pszRel, pszNewRel);
    MoveValue(c_szKept, pszRel, pszNewRel);

    for (n = WORKSPACE_DEFAULT + 1; n <= WORKSPACES_MAX; n++)
    {
        Settings_GetWorkspaceName(n, szName, ARRAYSIZE(szName));
        if (szName[0] == L'\0')
            continue;
        GetWorkspaceSection(c_szGroups, n, szSection);
        MoveValue(szSection, pszRel, pszNewRel);
        GetWorkspaceSection(c_szPlaces, n, szSection);
        MoveValue(szSection, pszRel, pszNewRel);
        GetWorkspaceSection(c_szWindows, n, szSection);
        MoveValue(szSection, pszRel, pszNewRel);
        GetWorkspaceSection(c_szKept, n, szSection);
        MoveValue(szSection, pszRel, pszNewRel);
    }
}

void Settings_ForgetGroup(const WCHAR *pszRel)
{
    Settings_RenameGroup(pszRel, NULL);
}
