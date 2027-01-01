/*
 * TEST_OPENREG.C
 *   Folders open in File Manager, and are given back; and the marks of the
 *   startup programs, which are in logonreg.c. These tests write to
 *   a registry of their own: a key that is deleted at the end, put in the
 *   place of HKEY_CURRENT_USER for this process only.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "logonreg.h"
#include "openreg.h"
#include "pathvar.h"
#include "settings.h"
#include "util.h"

#define FOLDERS     L"Software\\Classes\\Directory\\shell"
#define DRIVES      L"Software\\Classes\\Drive\\shell"
#define OURS        L"\"C:\\PMShell\\winfile.exe\" /folder \"%1\""

static WCHAR s_szKey[64];
static HKEY s_hkey;

static BOOL Begin(void)
{
    wnsprintfW(s_szKey, ARRAYSIZE(s_szKey), L"Software\\PMShell tests %u", GetCurrentProcessId());
    if (RegCreateKeyExW(HKEY_CURRENT_USER, s_szKey, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &s_hkey, NULL) != ERROR_SUCCESS)
        return FALSE;
    return RegOverridePredefKey(HKEY_CURRENT_USER, s_hkey) == ERROR_SUCCESS;
}

static void End(void)
{
    RegOverridePredefKey(HKEY_CURRENT_USER, NULL);
    RegCloseKey(s_hkey);
    SHDeleteKeyW(HKEY_CURRENT_USER, s_szKey);
}

static void Put(const WCHAR *pszKey, const WCHAR *pszText)
{
    CHECK(SHSetValueW(HKEY_CURRENT_USER, pszKey, NULL, REG_SZ, pszText,
        (DWORD)(lstrlenW(pszText) + 1) * sizeof(WCHAR)) == ERROR_SUCCESS);
}

static const WCHAR *Get(const WCHAR *pszKey)
{
    static WCHAR szText[MAX_PATH];
    DWORD cb = sizeof(szText);

    szText[0] = L'\0';
    SHGetValueW(HKEY_CURRENT_USER, pszKey, NULL, NULL, szText, &cb);
    return szText;
}

/* Explorer reads these, so the names have to be right, and they must be gone after a sign-out. */
static void the_marks_of_the_startup_programs_last_for_the_session(void)
{
    static const WCHAR *const apszMarks[] = { L"RunStuffHasBeenRun", L"StartupHasBeenRun" };
    WCHAR szKey[MAX_PATH];
    DWORD idSession = 0;
    HKEY hKey;
    UINT i;

    if (!Begin())
    {
        CHECK(!"a registry for the test");
        return;
    }

    LogonReg_ClaimStartup();
    LogonReg_ClaimStartup();
    CHECK(ProcessIdToSessionId(GetCurrentProcessId(), &idSession));

    for (i = 0; i < ARRAYSIZE(apszMarks); i++)
    {
        wnsprintfW(szKey, ARRAYSIZE(szKey),
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SessionInfo\\%u\\%s", idSession, apszMarks[i]);
        CHECK(RegOpenKeyExW(HKEY_CURRENT_USER, szKey, 0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS);
        RegCloseKey(hKey);

        /* Windows lets nothing lasting be made in a key that does not last. */
        lstrcatW(szKey, L"\\x");
        CHECK(RegCreateKeyExW(HKEY_CURRENT_USER, szKey, 0, NULL, 0, KEY_QUERY_VALUE, NULL, &hKey, NULL) ==
            ERROR_CHILD_MUST_BE_VOLATILE);
    }

    End();
}

static void folders_open_in_file_manager_and_are_given_back(void)
{
    if (!Begin())
    {
        CHECK(!"a registry for the test");
        return;
    }

    Put(FOLDERS L"\\other\\command", L"other.exe");
    CHECK(OpenReg_SetFolderOpener(L"C:\\PMShell\\winfile.exe"));
    CHECK_STR(Get(FOLDERS), L"open");
    CHECK_STR(Get(FOLDERS L"\\open\\command"), OURS);
    CHECK_STR(Get(DRIVES L"\\open\\command"), OURS);

    OpenReg_SetFolderOpener(NULL);
    CHECK_STR(Get(FOLDERS), L"");
    CHECK_STR(Get(FOLDERS L"\\open\\command"), L"");
    CHECK_STR(Get(FOLDERS L"\\other\\command"), L"other.exe");
    CHECK_STR(Get(DRIVES), L"");
    End();
}

static void a_file_manager_the_user_has_set_is_left_alone(void)
{
    if (!Begin())
    {
        CHECK(!"a registry for the test");
        return;
    }

    Put(FOLDERS, L"other");
    Put(DRIVES L"\\open\\command", L"other.exe");
    CHECK(!OpenReg_SetFolderOpener(L"C:\\PMShell\\winfile.exe"));
    CHECK_STR(Get(FOLDERS), L"other");
    CHECK_STR(Get(DRIVES L"\\open\\command"), L"other.exe");

    OpenReg_SetFolderOpener(NULL);
    CHECK_STR(Get(FOLDERS), L"other");
    CHECK_STR(Get(DRIVES L"\\open\\command"), L"other.exe");
    End();
}

/* What the commands in the README leave: "open" is named, but nothing is there. */
static void what_is_left_after_a_way_back_by_hand_is_not_taken_for_a_file_manager(void)
{
    if (!Begin())
    {
        CHECK(!"a registry for the test");
        return;
    }

    Put(FOLDERS, L"open");
    Put(DRIVES, L"open");
    CHECK(OpenReg_SetFolderOpener(L"C:\\PMShell\\winfile.exe"));
    CHECK_STR(Get(FOLDERS L"\\open\\command"), OURS);
    CHECK_STR(Get(DRIVES L"\\open\\command"), OURS);
    End();
}

/* Its name ends like ours, or the user has made another verb the default since. */
static void what_only_looks_like_ours_is_not_taken_away(void)
{
    if (!Begin())
    {
        CHECK(!"a registry for the test");
        return;
    }

    Put(FOLDERS, L"open");
    Put(FOLDERS L"\\open\\command", L"\"C:\\Tools\\MyWinFile.exe\" \"%1\"");
    CHECK(!OpenReg_SetFolderOpener(L"C:\\PMShell\\winfile.exe"));
    CHECK_STR(Get(FOLDERS L"\\open\\command"), L"\"C:\\Tools\\MyWinFile.exe\" \"%1\"");
    CHECK_STR(Get(DRIVES L"\\open\\command"), OURS);

    Put(DRIVES, L"other");
    Put(DRIVES L"\\open", L"Look inside");
    OpenReg_SetFolderOpener(NULL);
    CHECK_STR(Get(FOLDERS), L"open");
    CHECK_STR(Get(FOLDERS L"\\open\\command"), L"\"C:\\Tools\\MyWinFile.exe\" \"%1\"");
    CHECK_STR(Get(DRIVES), L"other");
    CHECK_STR(Get(DRIVES L"\\open"), L"Look inside");
    CHECK_STR(Get(DRIVES L"\\open\\command"), L"");
    End();
}

static BOOL HasDelegate(void)
{
    return SHGetValueW(HKEY_CURRENT_USER, FOLDERS L"\\open\\command", L"DelegateExecute", NULL, NULL, NULL) == ERROR_SUCCESS;
}

/* A program that opens folders without a command line: its value comes before any command. */
static void another_way_to_open_folders_is_left_alone(void)
{
    if (!Begin())
    {
        CHECK(!"a registry for the test");
        return;
    }

    SHSetValueW(HKEY_CURRENT_USER, FOLDERS L"\\open\\command", L"DelegateExecute", REG_SZ, L"{x}", 8);
    CHECK(!OpenReg_SetFolderOpener(L"C:\\PMShell\\winfile.exe"));
    CHECK_STR(Get(FOLDERS L"\\open\\command"), L"");
    CHECK(HasDelegate());

    /* It came while ours was there. */
    Put(FOLDERS L"\\open\\command", OURS);
    OpenReg_SetFolderOpener(NULL);
    CHECK_STR(Get(FOLDERS L"\\open\\command"), L"");
    CHECK(HasDelegate());
    End();
}

/* Windows XP; see shellplace.h. The user may have had it on. */
static void explorers_windows_get_a_program_of_their_own_and_back(void)
{
    static const WCHAR c_szKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced";
    DWORD dw = 7;
    DWORD cb = sizeof(dw);

    if (!Begin())
    {
        CHECK(!"a registry for the test");
        return;
    }

    CHECK(!OpenReg_SetSeparateFolders(TRUE));
    CHECK(SHGetValueW(HKEY_CURRENT_USER, c_szKey, L"SeparateProcess", NULL, &dw, &cb) == ERROR_SUCCESS);
    CHECK_INT(dw, 1);
    CHECK(OpenReg_SetSeparateFolders(TRUE));
    CHECK(OpenReg_SetSeparateFolders(FALSE));
    SHGetValueW(HKEY_CURRENT_USER, c_szKey, L"SeparateProcess", NULL, &dw, &cb);
    CHECK_INT(dw, 0);
    CHECK(!OpenReg_SetSeparateFolders(FALSE));
    End();
}

/* Windows 7 did nothing with a .zip, and Windows 11 asked for an app each time. */
static void archives_open_in_a_window_of_explorer_and_are_given_back(void)
{
    static const WCHAR c_szZip[] = L"Software\\Classes\\CompressedFolder\\shell\\open\\command";
    static const WCHAR c_szExplore[] = L"Software\\Classes\\CompressedFolder\\shell\\explore\\command";
    static const WCHAR c_szCab[] = L"Software\\Classes\\CABFolder\\shell\\open\\command";
    WCHAR szDelegate[64] = L"";
    DWORD cb = sizeof(szDelegate);
    HKEY hKey;

    if (!Begin())
    {
        CHECK(!"a registry for the test");
        return;
    }

    Put(c_szCab, L"other.exe");
    OpenReg_SetArchives(TRUE);
    CHECK_STR(Get(c_szCab), L"other.exe");

    /* Windows XP has a command of its own there, and keeps it. */
    if (SHGetValueW(HKEY_LOCAL_MACHINE, c_szZip, L"DelegateExecute", NULL, szDelegate, &cb) != ERROR_SUCCESS)
        CHECK_STR(Get(c_szZip), L"");
    else
    {
        CHECK(StrStrIW(Get(c_szZip), L"\\explorer.exe\" \"%1\"") != NULL);
        CHECK(StrStrIW(Get(c_szExplore), L"\\explorer.exe\" \"%1\"") != NULL);
        CHECK_STR(Get(L"Software\\Classes\\CompressedFolder\\shell"), L"explore");
        cb = sizeof(szDelegate);
        CHECK(SHGetValueW(HKEY_CURRENT_USER, c_szZip, L"DelegateExecute", NULL, szDelegate, &cb) == ERROR_SUCCESS);
        CHECK_STR(szDelegate, L"");
    }

    OpenReg_SetArchives(FALSE);
    CHECK_STR(Get(c_szCab), L"other.exe");
    CHECK(RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Classes\\CompressedFolder", 0, KEY_QUERY_VALUE, &hKey) ==
        ERROR_FILE_NOT_FOUND);
    End();
}

static const WCHAR *GetPathVar(DWORD *pdwType)
{
    static WCHAR szText[1024];
    DWORD cb = sizeof(szText);
    HKEY hKey;

    lstrcpyW(szText, L"none");
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Environment", 0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS)
    {
        RegQueryValueExW(hKey, L"Path", NULL, pdwType, (BYTE *)szText, &cb);
        RegCloseKey(hKey);
    }
    return szText;
}

static void PutPathVar(DWORD dwType, const WCHAR *pszText, DWORD cch)
{
    CHECK(SHSetValueW(HKEY_CURRENT_USER, L"Environment", L"Path", dwType, pszText, cch * sizeof(WCHAR)) ==
        ERROR_SUCCESS);
}

static void CheckChange(const WCHAR *pszPath, const WCHAR *pszOld, const WCHAR *pszNew, const WCHAR *pszWant,
    BOOL fWant)
{
    BOOL fAdded;
    WCHAR *pszGot = PathVar_Change(pszPath, pszOld, pszNew, &fAdded);

    CHECK_STR(pszGot, pszWant);
    CHECK_INT(fAdded, fWant);
    Mem_Free(pszGot);
}

static void pmshells_folder_is_put_in_path_and_taken_out_again(void)
{
    static const WCHAR c_szTheirs[] = L"%USERPROFILE%\\bin;;\"C:\\a;b\";C:\\Tools\\";
    WCHAR szWant[256];
    DWORD dwType = 0;

    /* Everything else stays as it was written. */
    CheckChange(L"", NULL, L"C:\\PM", L"C:\\PM", TRUE);
    CheckChange(L"C:\\x;", NULL, L"C:\\PM", L"C:\\x;C:\\PM", TRUE);
    CheckChange(L"c:\\pm\\;C:\\x", NULL, L"C:\\PM", L"c:\\pm\\;C:\\x", FALSE);
    CheckChange(L"C:\\x;C:\\PM;C:\\y", L"C:\\PM", L"D:\\New", L"C:\\x;C:\\y;D:\\New", TRUE);
    CheckChange(L"C:\\PM;C:\\PM2", L"C:\\PM", NULL, L"C:\\PM2", FALSE);
    CheckChange(L"C:\\PM", L"C:\\PM", NULL, L"", FALSE);

    if (!Begin())
    {
        CHECK(!"a registry for the test");
        return;
    }
    Settings_SetPathFolder(NULL);

    /* There was none. */
    CHECK(PathVar_SetFolder(L"C:\\PM"));
    CHECK_STR(GetPathVar(&dwType), L"C:\\PM");
    CHECK_INT(dwType, REG_EXPAND_SZ);
    CHECK(PathVar_SetFolder(NULL));
    CHECK_STR(GetPathVar(&dwType), L"none");

    /* Theirs, without the zero at the end, and the folder of a PMShell that moves. */
    PutPathVar(REG_EXPAND_SZ, c_szTheirs, (DWORD)lstrlenW(c_szTheirs));
    CHECK(PathVar_SetFolder(L"C:\\PM"));
    CHECK(PathVar_SetFolder(L"D:\\PM"));
    wnsprintfW(szWant, ARRAYSIZE(szWant), L"%s;D:\\PM", c_szTheirs);
    CHECK_STR(GetPathVar(&dwType), szWant);
    CHECK_INT(dwType, REG_EXPAND_SZ);
    CHECK(PathVar_SetFolder(NULL));
    CHECK_STR(GetPathVar(&dwType), c_szTheirs);

    /* What the user has put there is not ours to take; what they took out stays out. */
    PutPathVar(REG_SZ, L"C:\\PM", 6);
    CHECK(PathVar_SetFolder(L"C:\\PM"));
    CHECK(PathVar_SetFolder(NULL));
    CHECK_STR(GetPathVar(&dwType), L"C:\\PM");
    CHECK(PathVar_SetFolder(L"D:\\PM"));
    PutPathVar(REG_SZ, L"C:\\x", 5);
    CHECK(PathVar_SetFolder(L"D:\\PM"));
    CHECK_STR(GetPathVar(&dwType), L"C:\\x");
    CHECK_INT(dwType, REG_SZ);

    /* One that is no text is left alone. */
    Settings_SetPathFolder(NULL);
    PutPathVar(REG_BINARY, L"ab", 2);
    CHECK(!PathVar_SetFolder(L"C:\\PM"));
    GetPathVar(&dwType);
    CHECK_INT(dwType, REG_BINARY);
    Settings_SetPathFolder(NULL);
    End();
}

void Tests_OpenReg(void)
{
    Test_Suite("Which program opens folders");

    RUN(the_marks_of_the_startup_programs_last_for_the_session);
    RUN(folders_open_in_file_manager_and_are_given_back);
    RUN(a_file_manager_the_user_has_set_is_left_alone);
    RUN(what_is_left_after_a_way_back_by_hand_is_not_taken_for_a_file_manager);
    RUN(what_only_looks_like_ours_is_not_taken_away);
    RUN(another_way_to_open_folders_is_left_alone);
    RUN(archives_open_in_a_window_of_explorer_and_are_given_back);
    RUN(explorers_windows_get_a_program_of_their_own_and_back);
    RUN(pmshells_folder_is_put_in_path_and_taken_out_again);
}
