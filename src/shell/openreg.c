/*
 * OPENREG.C
 *   How Windows finds our two programs, for this user.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "openreg.h"
#include "pathvar.h"
#include "util.h"

/*
 * Files that are folders, and drives. Not the wider class "Folder", which
 * also has Control Panel and other places that have no path to open.
 */
static const WCHAR *const c_apszClasses[] = { L"Directory", L"Drive" };

/*
 * Archives that Explorer shows as folders, such as .zip and .7z. Windows gives them to the Explorer that is the
 * shell, not to a program: without that Windows 7 does nothing, and Windows 11 asks each time for an app.
 */
static const WCHAR *const c_apszArchives[] = { L"CompressedFolder", L"ArchiveFolder", L"CABFolder" };
static const WCHAR c_szByShell[] = L"{11dbb47c-a525-400b-9e80-a54615a090c0}";
static const WCHAR c_szDelegate[] = L"DelegateExecute";
static const WCHAR c_szCommand[] = L"\\command";

/* The names that the Run dialog and Task Manager know without a folder. */
static const WCHAR c_szRunName[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\pmshell.exe";

/* "Launch folder windows in a separate process", in Explorer's folder options. */
static const WCHAR c_szAdvanced[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced";
static const WCHAR c_szSeparate[] = L"SeparateProcess";

/* "Desktop icon settings": 1 for what the user has hidden, 0 for what is shown. */
static const WCHAR c_szHidden[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\HideDesktopIcons\\NewStartPanel";

static const WCHAR c_szOpen[] = L"open";

/*
 * Windows 11 asks for an app whenever a .zip is to be opened by the name "open", whatever command is there. Most
 * programs give no name and get the default, so that is another one, which Windows has words for in every language.
 */
static const WCHAR c_szExplore[] = L"explore";
static const WCHAR *const c_apszVerbs[] = { c_szOpen, c_szExplore };

/* How our command ends; what another program calls winfile.exe has no /folder. */
static const WCHAR c_szEnd[] = L"\" /folder \"%1\"";
static const WCHAR c_szOurs[] = L"\\winfile.exe\" /folder \"%1\"";

static void ClassKey(WCHAR *pszOut, UINT cchOut, const WCHAR *pszClass, const WCHAR *pszRest)
{
    Str_Copy(pszOut, cchOut, L"Software\\Classes\\");
    Str_Cat(pszOut, cchOut, pszClass);
    Str_Cat(pszOut, cchOut, pszRest);
}

static BOOL GetText(const WCHAR *pszKey, WCHAR *pszOut, UINT cchOut)
{
    DWORD cb = cchOut * sizeof(WCHAR);

    pszOut[0] = L'\0';
    return SHGetValueW(HKEY_CURRENT_USER, pszKey, NULL, NULL, pszOut, &cb) == ERROR_SUCCESS && pszOut[0] != L'\0';
}

static BOOL SetText(const WCHAR *pszKey, const WCHAR *pszText)
{
    return SHSetValueW(HKEY_CURRENT_USER, pszKey, NULL, REG_SZ, pszText,
        (DWORD)(lstrlenW(pszText) + 1) * sizeof(WCHAR)) == ERROR_SUCCESS;
}

static BOOL IsOurs(const WCHAR *pszCommand)
{
    int cch = lstrlenW(pszCommand);
    int cchOurs = ARRAYSIZE(c_szOurs) - 1;

    return cch > cchOurs && lstrcmpiW(pszCommand + cch - cchOurs, c_szOurs) == 0;
}

/* These three go only if they are empty now. */
static void DeleteEmptyKeys(const WCHAR *pszClass)
{
    static const WCHAR *const c_apszRest[] = { L"\\shell\\open", L"\\shell", L"" };
    WCHAR szKey[MAX_PATH];
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_apszRest); i++)
    {
        ClassKey(szKey, ARRAYSIZE(szKey), pszClass, c_apszRest[i]);
        SHDeleteEmptyKeyW(HKEY_CURRENT_USER, szKey);
    }
}

/* Takes away what SetClass wrote, and nothing else. */
static void ClearClass(const WCHAR *pszClass)
{
    WCHAR szKey[MAX_PATH];
    WCHAR szCommand[MAX_PATH + 16];

    ClassKey(szKey, ARRAYSIZE(szKey), pszClass, L"\\shell\\open\\command");
    if (!GetText(szKey, szCommand, ARRAYSIZE(szCommand)) || !IsOurs(szCommand))
        return;

    SHDeleteValueW(HKEY_CURRENT_USER, szKey, NULL);
    SHDeleteEmptyKeyW(HKEY_CURRENT_USER, szKey);

    /* The user may have made another one the default since. */
    ClassKey(szKey, ARRAYSIZE(szKey), pszClass, L"\\shell");
    if (GetText(szKey, szCommand, ARRAYSIZE(szCommand)) && lstrcmpiW(szCommand, c_szOpen) == 0)
        SHDeleteValueW(HKEY_CURRENT_USER, szKey, NULL);

    DeleteEmptyKeys(pszClass);
}

static BOOL SetClass(const WCHAR *pszClass, const WCHAR *pszProgram)
{
    WCHAR szShellKey[MAX_PATH];
    WCHAR szCommandKey[MAX_PATH];
    WCHAR szCommand[MAX_PATH + 16];

    ClassKey(szShellKey, ARRAYSIZE(szShellKey), pszClass, L"\\shell");
    ClassKey(szCommandKey, ARRAYSIZE(szCommandKey), pszClass, L"\\shell\\open\\command");

    /* "open" with no command is what a way back by hand leaves; it opens nothing. */
    if ((GetText(szShellKey, szCommand, ARRAYSIZE(szCommand)) && lstrcmpiW(szCommand, c_szOpen) != 0) ||
        GetText(szCommandKey, szCommand, ARRAYSIZE(szCommand)))
        return FALSE;

    /* A program that opens folders without a command line; Windows would ask it before us. */
    if (SHGetValueW(HKEY_CURRENT_USER, szCommandKey, c_szDelegate, NULL, NULL, NULL) == ERROR_SUCCESS)
        return FALSE;

    Str_Copy(szCommand, ARRAYSIZE(szCommand), L"\"");
    Str_Cat(szCommand, ARRAYSIZE(szCommand), pszProgram);
    Str_Cat(szCommand, ARRAYSIZE(szCommand), c_szEnd);

    /* The command first: a default that leads nowhere would open nothing at all. */
    return SetText(szCommandKey, szCommand) && SetText(szShellKey, c_szOpen);
}

/* An Explorer of its own shows the archive. */
static void MakeArchiveCommand(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szWindows[MAX_PATH];

    if (GetWindowsDirectoryW(szWindows, ARRAYSIZE(szWindows)) == 0)
        szWindows[0] = L'\0';
    Str_Copy(pszOut, cchOut, L"\"");
    Str_Cat(pszOut, cchOut, szWindows);
    Str_Cat(pszOut, cchOut, L"\\explorer.exe\" \"%1\"");
}

static void ArchiveKey(WCHAR *pszOut, UINT cchOut, const WCHAR *pszClass, const WCHAR *pszVerb, const WCHAR *pszRest)
{
    ClassKey(pszOut, cchOut, pszClass, L"\\shell\\");
    Str_Cat(pszOut, cchOut, pszVerb);
    Str_Cat(pszOut, cchOut, pszRest);
}

static void ClearArchive(const WCHAR *pszClass, const WCHAR *pszCommand)
{
    WCHAR szKey[MAX_PATH];
    WCHAR szText[MAX_PATH + 16];
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_apszVerbs); i++)
    {
        ArchiveKey(szKey, ARRAYSIZE(szKey), pszClass, c_apszVerbs[i], c_szCommand);
        if (!GetText(szKey, szText, ARRAYSIZE(szText)) || lstrcmpiW(szText, pszCommand) != 0)
            continue;

        SHDeleteValueW(HKEY_CURRENT_USER, szKey, NULL);
        SHDeleteValueW(HKEY_CURRENT_USER, szKey, c_szDelegate);
        SHDeleteEmptyKeyW(HKEY_CURRENT_USER, szKey);
        ArchiveKey(szKey, ARRAYSIZE(szKey), pszClass, c_apszVerbs[i], L"");
        SHDeleteEmptyKeyW(HKEY_CURRENT_USER, szKey);

        ClassKey(szKey, ARRAYSIZE(szKey), pszClass, L"\\shell");
        if (GetText(szKey, szText, ARRAYSIZE(szText)) && lstrcmpiW(szText, c_apszVerbs[i]) == 0)
            SHDeleteValueW(HKEY_CURRENT_USER, szKey, NULL);
    }

    DeleteEmptyKeys(pszClass);
}

/* Only where Windows would ask the shell, and the user has nothing of their own. */
static void SetArchive(const WCHAR *pszClass, const WCHAR *pszCommand)
{
    WCHAR szKey[MAX_PATH];
    WCHAR szText[MAX_PATH + 16];
    DWORD cb = sizeof(szText);
    BOOL fSet = TRUE;
    UINT i;

    ArchiveKey(szKey, ARRAYSIZE(szKey), pszClass, c_szOpen, c_szCommand);
    if (SHGetValueW(HKEY_LOCAL_MACHINE, szKey, c_szDelegate, NULL, szText, &cb) != ERROR_SUCCESS ||
        lstrcmpiW(szText, c_szByShell) != 0)
        return;

    ClassKey(szKey, ARRAYSIZE(szKey), pszClass, L"\\shell");
    if (GetText(szKey, szText, ARRAYSIZE(szText)))
        return;
    for (i = 0; i < ARRAYSIZE(c_apszVerbs); i++)
    {
        ArchiveKey(szKey, ARRAYSIZE(szKey), pszClass, c_apszVerbs[i], c_szCommand);
        if (GetText(szKey, szText, ARRAYSIZE(szText)) ||
            SHGetValueW(HKEY_CURRENT_USER, szKey, c_szDelegate, NULL, NULL, NULL) == ERROR_SUCCESS)
            return;
    }

    for (i = 0; i < ARRAYSIZE(c_apszVerbs); i++)
    {
        ArchiveKey(szKey, ARRAYSIZE(szKey), pszClass, c_apszVerbs[i], c_szCommand);

        /* An empty one hides that of Windows, and then the command counts. */
        if (!SetText(szKey, pszCommand) ||
            SHSetValueW(HKEY_CURRENT_USER, szKey, c_szDelegate, REG_SZ, L"", sizeof(WCHAR)) != ERROR_SUCCESS)
            fSet = FALSE;
    }

    /* The default last: one that leads nowhere would open nothing at all. */
    ClassKey(szKey, ARRAYSIZE(szKey), pszClass, L"\\shell");
    if (fSet)
        SetText(szKey, c_szExplore);
}

void OpenReg_SetArchives(BOOL fOpen)
{
    WCHAR szCommand[MAX_PATH + 16];
    UINT i;

    MakeArchiveCommand(szCommand, ARRAYSIZE(szCommand));
    for (i = 0; i < ARRAYSIZE(c_apszArchives); i++)
    {
        ClearArchive(c_apszArchives[i], szCommand);
        if (fOpen)
            SetArchive(c_apszArchives[i], szCommand);
    }

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
}

BOOL OpenReg_SetRunName(const WCHAR *pszProgram)
{
    WCHAR szFolder[MAX_PATH];
    LSTATUS lResult;
    BOOL fPath;

    if (pszProgram != NULL)
    {
        Str_Copy(szFolder, ARRAYSIZE(szFolder), pszProgram);
        fPath = PathRemoveFileSpecW(szFolder) && PathVar_SetFolder(szFolder);
        return SetText(c_szRunName, pszProgram) && fPath;
    }

    PathVar_SetFolder(NULL);
    lResult = SHDeleteKeyW(HKEY_CURRENT_USER, c_szRunName);
    return lResult == ERROR_SUCCESS || lResult == ERROR_FILE_NOT_FOUND;
}

BOOL OpenReg_IsPlaceShown(const WCHAR *pszId, BOOL fIfUnsaid)
{
    DWORD dwHidden = 0;
    DWORD cb = sizeof(dwHidden);

    if (SHGetValueW(HKEY_CURRENT_USER, c_szHidden, pszId, NULL, &dwHidden, &cb) != ERROR_SUCCESS)
        return fIfUnsaid;
    return dwHidden == 0;
}

BOOL OpenReg_SetSeparateFolders(BOOL fSeparate)
{
    DWORD dwWas = 0;
    DWORD dwNew = fSeparate ? 1 : 0;
    DWORD cb = sizeof(dwWas);

    if (SHGetValueW(HKEY_CURRENT_USER, c_szAdvanced, c_szSeparate, NULL, &dwWas, &cb) != ERROR_SUCCESS)
        dwWas = 0;
    if ((dwWas != 0) != fSeparate)
        SHSetValueW(HKEY_CURRENT_USER, c_szAdvanced, c_szSeparate, REG_DWORD, &dwNew, sizeof(dwNew));
    return dwWas != 0;
}

BOOL OpenReg_SetFolderOpener(const WCHAR *pszProgram)
{
    BOOL fDone = TRUE;
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_apszClasses); i++)
    {
        ClearClass(c_apszClasses[i]);

        if (pszProgram != NULL && !SetClass(c_apszClasses[i], pszProgram))
            fDone = FALSE;
    }

    /* Programs that run already keep a note of who opens what. */
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return fDone;
}
