/*
 * TEST_ITEMS.C
 *   The order of the items in a group, starting one minimized, New Program
 *   Item, and files that become items.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "group.h"
#include "shortcut.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"

static void Command(UINT id)
{
    SendMessageW(g_hwndFrame, WM_COMMAND, id, 0);
    Pump();
}

/* The items of the group as its list shows them: "Calculator, Common Pad". */
static const WCHAR *Items(const WCHAR *pszGroup)
{
    static WCHAR s_szAll[1024];
    PMGROUP *pg = Group(pszGroup);
    int i;

    s_szAll[0] = L'\0';
    for (i = 0; pg != NULL && i < ListCount(pg); i++)
    {
        if (i > 0)
            Str_Cat(s_szAll, ARRAYSIZE(s_szAll), L", ");
        Str_Cat(s_szAll, ARRAYSIZE(s_szAll), ListItem(pg, i));
    }
    return s_szAll;
}

static void a_group_can_be_sorted_in_four_ways(void)
{
    Fixture_Reset();
    CHECK_STR(Items(L"Main"), L"Calculator, Common Pad, Notepad, Paint");

    /* Not by an arrow key: how many stand side by side depends on the size that the tests before have left. */
    GroupWnd_Select(Group(L"Main"), 1);
    Command(IDM_ITEMS_NAMEBACK);
    CHECK_STR(Items(L"Main"), L"Paint, Notepad, Common Pad, Calculator");
    CHECK_STR(SelectedItem(), L"Common Pad");

    /* Moving one makes an order of one's own, out of what is there, and the user goes with it. */
    Key(VK_UP, WITH_CTRL);
    CHECK_STR(Items(L"Main"), L"Paint, Common Pad, Notepad, Calculator");
    CHECK_STR(SelectedItem(), L"Common Pad");
    CHECK_STR(Focus(), L"list of Main");
    Key(VK_UP, WITH_CTRL);
    Key(VK_UP, WITH_CTRL);
    CHECK_STR(Items(L"Main"), L"Common Pad, Paint, Notepad, Calculator");

    /* It outlives another one, and F5. */
    Command(IDM_ITEMS_NAME);
    CHECK_STR(Items(L"Main"), L"Calculator, Common Pad, Notepad, Paint");
    Command(IDM_ITEMS_OWN);
    Key(VK_F5, 0);
    CHECK_STR(Items(L"Main"), L"Common Pad, Paint, Notepad, Calculator");

    /* By what is started: not while the user is there, but once they are gone. */
    Command(IDM_ITEMS_OPENED);
    Key(VK_END, 0);
    Key(VK_RETURN, 0);
    CHECK_STR(Items(L"Main"), L"Calculator, Common Pad, Notepad, Paint");
    SendMessageW(g_hwndFrame, WM_ACTIVATEAPP, FALSE, 0);
    Pump();
    CHECK_STR(Items(L"Main"), L"Paint, Calculator, Common Pad, Notepad");
    SendMessageW(g_hwndFrame, WM_ACTIVATEAPP, TRUE, 0);
    Pump();
}

static void shift_enter_starts_an_item_minimized(void)
{
    Fixture_Reset();
    Key(VK_RETURN, WITH_SHIFT);
    CHECK_INT(g_outside.cLaunches, 1);
    CHECK(g_outside.fMinimized);
    CHECK(!g_outside.fAsAdministrator);

    Key(VK_RETURN, 0);
    CHECK_INT(g_outside.cLaunches, 2);
    CHECK(!g_outside.fMinimized);

    Key('F', WITH_CTRL);
    Type(L"solit");
    Key(VK_RETURN, WITH_SHIFT);
    CHECK_INT(g_outside.cLaunches, 3);
    CHECK(g_outside.fMinimized);
}

#define KEY_CTRLALTW    MAKEWORD('W', HOTKEYF_CONTROL | HOTKEYF_ALT)

static WCHAR s_szProgram[MAX_PATH];
static int s_cAsked;

static void FillIn(HWND hwndDlg, const WCHAR *pszName)
{
    Dialog_SetText(hwndDlg, IDC_NAME, pszName);
    Dialog_SetText(hwndDlg, IDC_COMMAND, s_szProgram);
}

static void MakeEditor(HWND hwndDlg)
{
    FillIn(hwndDlg, L"Editor");
    Dialog_SetText(hwndDlg, IDC_WORKFOLDER, Fixture_Folder());
    SendDlgItemMessageW(hwndDlg, IDC_ITEMKEY, HKM_SETHOTKEY, KEY_CTRLALTW, 0);
    CheckDlgButton(hwndDlg, IDC_RUNMINIMIZED, BST_CHECKED);
    Dialog_Press(hwndDlg, IDC_CHANGEICON);
    Dialog_Press(hwndDlg, IDOK);
}

/* The key is refused first, and then the program is told to be there. */
static void MakeTwin(HWND hwndDlg)
{
    FillIn(hwndDlg, L"Second");
    SendDlgItemMessageW(hwndDlg, IDC_ITEMKEY, HKM_SETHOTKEY, KEY_CTRLALTW, 0);
    Dialog_Press(hwndDlg, IDOK);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"Editor in the group Main has this shortcut key") != NULL);
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_ITEMKEY));

    SendDlgItemMessageW(hwndDlg, IDC_ITEMKEY, HKM_SETHOTKEY, 0, 0);
    g_outside.nAnswer = IDCANCEL;
    Dialog_Press(hwndDlg, IDOK);
    s_cAsked = g_outside.cMessages;
    CHECK(StrStrW(g_outside.szMessage, L"Editor in the group Main starts the same program") != NULL);
    CHECK(IsWindow(hwndDlg));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void a_new_item_has_all_that_program_manager_asked_for(void)
{
    WCHAR szFolder[MAX_PATH] = L"", szIcon[MAX_PATH] = L"";
    IShellLinkW *pLink = NULL;
    IPersistFile *pFile = NULL;
    int nShow = 0, iIcon = 0;

    Fixture_Reset();
    GetModuleFileNameW(NULL, s_szProgram, ARRAYSIZE(s_szProgram));
    PathQuoteSpacesW(s_szProgram);
    g_outside.pszIconPicked = L"C:\\pictures.dll";
    g_outside.iIconPicked = 7;

    OnNextDialog(MakeEditor);
    Key('N', WITH_CTRL);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cMessages, 0);
    CHECK_STR(SelectedItem(), L"Editor");
    CHECK_INT(Shortcut_ReadKey(Fixture_Path(L"user\\Editor.lnk")), KEY_CTRLALTW);

    CHECK(SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&pLink)));
    if (pLink != NULL && SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
    {
        IPersistFile_Load(pFile, Fixture_Path(L"user\\Editor.lnk"), STGM_READ);
        IShellLinkW_GetWorkingDirectory(pLink, szFolder, ARRAYSIZE(szFolder));
        IShellLinkW_GetShowCmd(pLink, &nShow);
        IShellLinkW_GetIconLocation(pLink, szIcon, ARRAYSIZE(szIcon), &iIcon);
        IPersistFile_Release(pFile);
    }
    if (pLink != NULL)
        IShellLinkW_Release(pLink);
    CHECK_STR(szFolder, Fixture_Folder());
    CHECK_INT(nShow, SW_SHOWMINNOACTIVE);
    CHECK_STR(szIcon, L"C:\\pictures.dll");
    CHECK_INT(iIcon, 7);

    OnNextDialog(MakeTwin);
    Key('N', WITH_CTRL);
    CHECK(DialogCameUp());
    CHECK_INT(s_cAsked, 2);
    CHECK(!Fixture_Exists(L"user\\Second.lnk"));
}

static void copied_files_become_items(void)
{
    WCHAR szFiles[3 * MAX_PATH];
    WCHAR *psz = szFiles;

    Fixture_Reset();
    CHECK(Fixture_MakeFile(L"Letter.txt"));
    CHECK(Fixture_MakeFile(L"Paint.exe"));

    /* Nothing is there to paste: no silence. */
    Key('V', WITH_CTRL);
    CHECK_INT(g_outside.cMessages, 1);

    Str_Copy(psz, MAX_PATH, Fixture_Path(L"Letter.txt"));
    psz += lstrlenW(psz) + 1;
    Str_Copy(psz, MAX_PATH, Fixture_Path(L"Paint.exe"));
    psz[lstrlenW(psz) + 1] = L'\0';
    g_outside.pszCopied = szFiles;

    Key('V', WITH_CTRL);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_STR(Items(L"Main"), L"Calculator, Common Pad, Letter, Notepad, Paint, Paint (2)");
    CHECK_STR(SelectedItem(), L"Letter");
    CHECK_STR(Focus(), L"list of Main");
    CHECK_STR(FindBoxStatus(), L"2 new items");
    CHECK(Fixture_Exists(L"Letter.txt"));

    /* Once more: both are there, and No leaves them at that. */
    g_outside.nAnswer = IDNO;
    Key('V', WITH_CTRL);
    CHECK_INT(g_outside.cMessages, 2);
    CHECK(StrStrW(g_outside.szMessage, L"2 of these files") == g_outside.szMessage);
    CHECK_INT(ListCount(Group(L"Main")), 6);

    DeleteFileW(Fixture_Path(L"Letter.txt"));
    DeleteFileW(Fixture_Path(L"Paint.exe"));
}

void Tests_Items(void)
{
    Test_Suite("Items in a group");

    RUN(a_group_can_be_sorted_in_four_ways);
    RUN(shift_enter_starts_an_item_minimized);
    RUN(a_new_item_has_all_that_program_manager_asked_for);
    RUN(copied_files_become_items);
}
