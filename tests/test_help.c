/*
 * TEST_HELP.C
 *   F1 and the help file, the list of keys on Shift+F1, and About PMShell.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "help.h"
#include "textdlg.h"
#include "util.h"
#include "version.h"

#include <shlwapi.h>

/* The class of the window of Windows' help viewer. */
#define VIEWER_CLASS    L"HH Parent"

static void f1_opens_the_help_file(void)
{
    Fixture_Reset();
    CHECK(Fixture_MakeFile(L"pmshell.chm"));

    Key(VK_F1, 0);

    CHECK_INT(g_outside.cStarted, 1);
    CHECK(StrStrIW(g_outside.szStarted, L"\\hh.exe\" \"") != NULL);
    CHECK(StrStrIW(g_outside.szStarted, L"\\pmshell.chm\"") != NULL);
    CHECK_INT(g_outside.cMessages, 0);
}

/* Every command under this menu that can be chosen has a page. */
static void CheckPages(HMENU hMenu)
{
    char szWhat[64];
    int i;

    for (i = 0; i < GetMenuItemCount(hMenu); i++)
    {
        UINT id = GetMenuItemID(hMenu, i);

        if (id == (UINT)-1)
            CheckPages(GetSubMenu(hMenu, i));
        else if (id != 0)
        {
            wsprintfA(szWhat, "command %u has a page", id);
            Test_Check(Help_GetPage(id) != NULL, szWhat, __FILE__, __LINE__);
        }
    }
}

static void f1_in_a_menu_opens_the_page_about_the_command(void)
{
    HELPINFO hi;

    Fixture_Reset();
    CHECK(Fixture_MakeFile(L"pmshell.chm"));
    CheckPages(GetMenu(g_hwndFrame));

    ZeroMemory(&hi, sizeof(hi));
    hi.cbSize = sizeof(hi);
    hi.iContextType = HELPINFO_MENUITEM;
    hi.iCtrlId = IDM_FILE_PASTE;
    SendMessageW(g_hwndFrame, WM_HELP, 0, (LPARAM)&hi);

    CHECK_INT(g_outside.cStarted, 1);
    CHECK(StrStrIW(g_outside.szStarted, L"paste_items.htm") != NULL);
}

static WCHAR s_szKeys[16384];

/* It is read from its beginning, line by line, is there to its end, and Escape closes it. */
static void ReadKeys(HWND hwndDlg)
{
    HWND hwndField = GetDlgItem(hwndDlg, IDC_TEXTFIELD);

    CHECK(GetFocus() == hwndField);
    CHECK_INT(SendMessageW(hwndField, EM_GETSEL, 0, 0), 0);
    CHECK(SendMessageW(hwndField, EM_GETLINECOUNT, 0, 0) > 50);
    GetWindowTextW(hwndField, s_szKeys, ARRAYSIZE(s_szKeys));
    CHECK(StrStrW(s_szKeys, L"In a group:\r\n") == s_szKeys);
    CHECK(StrStrW(s_szKeys, L"Windows+E: File Manager") != NULL);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void shift_f1_shows_the_list_of_keys(void)
{
    Fixture_Reset();
    CHECK(Fixture_MakeFile(L"pmshell.chm"));

    OnNextDialog(ReadKeys);
    Key(VK_F1, WITH_SHIFT);

    CHECK_INT(g_outside.cStarted, 0);
    CHECK(DialogCameUp());
    CHECK(StrStrW(Str_Load(IDS_KEYS), L"\nShift+F1: this list\n") != NULL);
}

static void f1_without_a_help_file_shows_the_list_of_keys(void)
{
    Fixture_Reset();
    DeleteFileW(Fixture_Path(L"pmshell.chm"));

    OnNextDialog(ReadKeys);
    Key(VK_F1, 0);

    CHECK_INT(g_outside.cStarted, 0);
    CHECK(DialogCameUp());
}

static void f1_without_a_help_viewer_shows_the_list_of_keys(void)
{
    Fixture_Reset();
    CHECK(Fixture_MakeFile(L"pmshell.chm"));
    g_outside.fStartFails = TRUE;

    OnNextDialog(ReadKeys);
    Key(VK_F1, 0);

    CHECK_INT(g_outside.cStarted, 1);
    CHECK(DialogCameUp());
}

static void f1_with_the_help_open_goes_to_it(void)
{
    WNDCLASSW wc;
    HWND hwndOther;
    HWND hwndHelp;

    Fixture_Reset();
    CHECK(Fixture_MakeFile(L"pmshell.chm"));

    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = g_hInst;
    wc.lpszClassName = VIEWER_CLASS;
    RegisterClassW(&wc);

    /* The help of another program is not ours. */
    hwndOther = CreateWindowW(VIEWER_CLASS, L"Other Help", WS_POPUP, 0, 0, 9, 9, NULL, NULL, g_hInst, NULL);
    Key(VK_F1, 0);
    CHECK_INT(g_outside.cStarted, 1);
    CHECK_INT(g_outside.cSwitches, 0);

    hwndHelp = CreateWindowW(VIEWER_CLASS, L"PMShell Help", WS_POPUP, 0, 0, 9, 9, NULL, NULL, g_hInst, NULL);
    Key(VK_F1, 0);
    CHECK_INT(g_outside.cStarted, 1);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(hwndHelp != NULL && g_outside.hwndSwitchedTo == hwndHelp);

    DestroyWindow(hwndHelp);
    DestroyWindow(hwndOther);
    UnregisterClassW(VIEWER_CLASS, g_hInst);
}

/* With the mark of a download on it, the viewer shows the contents and empty pages. */
static void the_mark_of_a_download_is_taken_off_the_help_file(void)
{
    WCHAR szMark[MAX_PATH];
    HANDLE hFile;

    Fixture_Reset();
    CHECK(Fixture_MakeFile(L"pmshell.chm"));
    wnsprintfW(szMark, ARRAYSIZE(szMark), L"%s:Zone.Identifier", Fixture_Path(L"pmshell.chm"));
    hFile = CreateFileW(szMark, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(hFile != INVALID_HANDLE_VALUE);
    CloseHandle(hFile);

    Key(VK_F1, 0);

    CHECK(GetFileAttributesW(szMark) == INVALID_FILE_ATTRIBUTES);
    CHECK(Fixture_Exists(L"pmshell.chm"));
}

/* The list of keys outgrew the room for it once, and its last lines were missing without a word. */
static void no_text_is_cut_off(void)
{
    const WCHAR *pszWhole;
    UINT cTexts = 0;
    UINT ids;

    for (ids = 1; ids < 0x2000; ids++)
    {
        /* With no room given, Windows answers with the length of the text itself. */
        int cch = LoadStringW(g_hInst, ids, (WCHAR *)&pszWhole, 0);

        if (cch <= 0)
            continue;
        cTexts++;
        if (lstrlenW(Str_Load(ids)) != cch)
            CHECK_INT(ids, 0);
    }
    CHECK(cTexts > 100);
}

static WCHAR s_szAbout[2048];

static void ReadAbout(HWND hwndDlg)
{
    HWND hwndField = GetDlgItem(hwndDlg, IDC_TEXTFIELD);

    GetWindowTextW(hwndField, s_szAbout, ARRAYSIZE(s_szAbout));
    CHECK(GetFocus() == hwndField);
    CHECK_INT(SendMessageW(hwndField, EM_GETSEL, 0, 0), 0);
    CHECK(GetWindowLongW(hwndField, GWL_STYLE) & ES_READONLY);
    CHECK_STR(AccessibleName(hwndField), L"Version and license:");
    CHECK(SendDlgItemMessageW(hwndDlg, IDC_ABOUTPICTURE, STM_GETICON, 0, 0) != 0);
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* Windows' own box had no field to read or copy from, and its version was not that of PMShell. */
static void about_pmshell_can_be_read_line_by_line(void)
{
    Fixture_Reset();
    OnNextDialog(ReadAbout);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_HELP_ABOUT, 0);
    CHECK(DialogCameUp());
    CHECK(StrStrW(s_szAbout, L"PMShell " TEXT(VER_STRING) L", ") == s_szAbout);
    CHECK(StrStrW(s_szAbout, L"\r\nWindows ") != NULL);
    CHECK(StrStrW(s_szAbout, L"Memory used by PMShell: ") != NULL);
    CHECK(StrStrW(s_szAbout, L"Memory used by PMShell: 0 bytes") == NULL);
    CHECK(StrStrW(s_szAbout, L"Physical memory available to Windows: ") != NULL);
    CHECK(StrStrW(s_szAbout, L"Windows: 0 KB") == NULL);
    CHECK(StrStrW(s_szAbout, L"https://github.com/tgeczy/pmshell") != NULL);
    CHECK(StrStrW(s_szAbout, L"MIT License.") != NULL);
}

void Tests_Help(void)
{
    RUN(no_text_is_cut_off);
    RUN(f1_opens_the_help_file);
    RUN(f1_in_a_menu_opens_the_page_about_the_command);
    RUN(shift_f1_shows_the_list_of_keys);
    RUN(f1_without_a_help_file_shows_the_list_of_keys);
    RUN(f1_without_a_help_viewer_shows_the_list_of_keys);
    RUN(f1_with_the_help_open_goes_to_it);
    RUN(about_pmshell_can_be_read_line_by_line);
    RUN(the_mark_of_a_download_is_taken_off_the_help_file);
}
