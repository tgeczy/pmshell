/*
 * SETTINGS.C
 *   What PMShell remembers between runs, in PMSHELL.INI.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "settings.h"
#include "grouporder.h"
#include "model.h"
#include "util.h"

PMSETTINGS g_settings;

static WCHAR s_szIniFile[MAX_PATH];

/* A settings file larger than this is not ours to rewrite. */
#define SETTINGS_FILE_MAX   (1024 * 1024)

static const WCHAR c_szSettings[] = L"Settings";
static const WCHAR c_szGroups[]   = L"Groups";
static const WCHAR c_szVisits[]   = L"Visits";
static const WCHAR c_szSeparateIsOurs[] = L"SeparateProcessIsOurs";
static const WCHAR c_szPlaces[]   = L"Places";

/* The group of Programs itself has no folder name; this stands for it. */
static const WCHAR c_szMainKey[]  = L"*";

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

static const WCHAR *GroupKey(const WCHAR *pszRel)
{
    return pszRel[0] != L'\0' ? pszRel : c_szMainKey;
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
    g_settings.fWinKey = ReadInt(c_szSettings, L"WindowsKey", FALSE);
    g_settings.fApps = ReadInt(c_szSettings, L"WindowsApps", FALSE);
    g_settings.fOwnWindows = ReadInt(c_szSettings, L"OwnWindows", TRUE);
    g_settings.fFoldersInExplorer = ReadInt(c_szSettings, L"FoldersInExplorer", FALSE);
    g_settings.nExplorerStart = ReadInt(c_szSettings, L"ExplorerStart", EXPLORER_THISPC) == EXPLORER_USERFOLDER ?
        EXPLORER_USERFOLDER : EXPLORER_THISPC;
    g_settings.nNoteMinutes = max(0, ReadInt(c_szSettings, L"NotificationMinutes", 0));
    g_settings.nGroupOrder = ReadInt(c_szSettings, L"GroupOrder", GROUPS_BYNAME);
    if (g_settings.nGroupOrder != GROUPS_BYVISITS && g_settings.nGroupOrder != GROUPS_BYHAND)
        g_settings.nGroupOrder = GROUPS_BYNAME;
    g_settings.nMenuGroups = min(max(0, ReadInt(c_szSettings, L"GroupsOnMenu", MENUGROUPS_DEFAULT)), MENUGROUPS_MAX);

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
    return WriteInt(c_szSettings, L"MinimizeOnUse", g_settings.fMinOnRun) &&
        WriteInt(c_szSettings, L"SaveOnExit", g_settings.fSaveOnExit) &&
        WriteInt(c_szSettings, L"WindowsKey", g_settings.fWinKey) &&
        WriteInt(c_szSettings, L"WindowsApps", g_settings.fApps) &&
        WriteInt(c_szSettings, L"OwnWindows", g_settings.fOwnWindows) &&
        WriteInt(c_szSettings, L"FoldersInExplorer", g_settings.fFoldersInExplorer) &&
        WriteInt(c_szSettings, L"ExplorerStart", g_settings.nExplorerStart) &&
        WriteInt(c_szSettings, L"NotificationMinutes", g_settings.nNoteMinutes) &&
        WriteInt(c_szSettings, L"GroupOrder", g_settings.nGroupOrder) &&
        WriteInt(c_szSettings, L"GroupsOnMenu", g_settings.nMenuGroups);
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
    int nState = ReadInt(c_szGroups, GroupKey(pszRel), nDefault);

    return (nState >= GS_MINIMIZED && nState <= GS_MAXIMIZED) ? nState : nDefault;
}

void Settings_ClearGroupStates(void)
{
    WritePrivateProfileStringW(c_szGroups, NULL, NULL, s_szIniFile);
}

void Settings_SetGroupState(const WCHAR *pszRel, int nState)
{
    WriteInt(c_szGroups, GroupKey(pszRel), nState);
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
    return ReadCount(c_szPlaces, pszRel);
}

void Settings_SavePlaces(PMGROUP *const *ppGroups, UINT cGroups)
{
    UINT cchAll = cGroups * (MAX_PATH + 16) + 1;
    WCHAR *pszAll = Mem_Alloc(cchAll * sizeof(WCHAR));
    UINT cch = 0;
    UINT i;

    if (pszAll == NULL || s_szIniFile[0] == L'\0')
    {
        Mem_Free(pszAll);
        return;
    }

    /* All in one go: each write by itself would write the whole file again. */
    for (i = 0; i < cGroups; i++)
        cch += (UINT)wnsprintfW(pszAll + cch, MAX_PATH + 16, L"%s=%u", GroupKey(ppGroups[i]->pszRel), i + 1) + 1;
    pszAll[cch] = L'\0';

    WritePrivateProfileSectionW(c_szPlaces, pszAll, s_szIniFile);
    Mem_Free(pszAll);
}

BOOL Settings_GetSeparateIsOurs(void)
{
    return ReadInt(c_szSettings, c_szSeparateIsOurs, FALSE);
}

void Settings_SetSeparateIsOurs(BOOL fOurs)
{
    WriteInt(c_szSettings, c_szSeparateIsOurs, fOurs);
}

void Settings_RenameGroup(const WCHAR *pszRel, const WCHAR *pszNewRel)
{
    const WCHAR *const c_apszSections[] = { c_szVisits, c_szPlaces };
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_apszSections); i++)
    {
        UINT c = ReadCount(c_apszSections[i], pszRel);

        if (c == 0)
            continue;

        /* The old one first: only the capitals may be new. */
        WriteCount(c_apszSections[i], pszRel, 0);
        WriteCount(c_apszSections[i], pszNewRel, c);
    }
}

void Settings_ForgetGroup(const WCHAR *pszRel)
{
    WriteCount(c_szVisits, pszRel, 0);
    WriteCount(c_szPlaces, pszRel, 0);
}
