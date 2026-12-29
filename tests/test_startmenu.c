/*
 * TEST_STARTMENU.C
 *   Reading the Start Menu into groups and items. The Start Menu read
 *   here is the one the fixture makes; fixture.h draws it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "shortcut.h"
#include "startmenu.h"

static PMMODEL s_model;

/* Reads the fixture's Start Menu afresh into s_model. */
static void Scan(void)
{
    Model_Free(&s_model);
    Fixture_BuildStartMenu();
    StartMenu_Scan(&s_model);
}

static PMGROUP *Find(const WCHAR *pszName)
{
    UINT i;

    for (i = 0; i < s_model.cGroups; i++)
    {
        if (lstrcmpW(s_model.ppGroups[i]->pszName, pszName) == 0)
            return s_model.ppGroups[i];
    }

    return NULL;
}

static void every_folder_is_a_group_and_main_comes_first(void)
{
    Scan();

    CHECK_INT(s_model.cGroups, 6);
    CHECK_STR(s_model.ppGroups[0]->pszName, L"Main");
    CHECK_STR(s_model.ppGroups[1]->pszName, L"Accessories");
    CHECK_STR(s_model.ppGroups[2]->pszName, L"Empty");
    CHECK_STR(s_model.ppGroups[3]->pszName, L"Games");
    CHECK_STR(s_model.ppGroups[4]->pszName, L"Shared");
    CHECK_STR(s_model.ppGroups[5]->pszName, L"Tools, Deep");
}

static void loose_shortcuts_of_both_start_menus_make_up_main(void)
{
    PMGROUP *pg;

    Scan();
    pg = Find(L"Main");

    CHECK(pg != NULL);
    if (pg == NULL)
        return;

    CHECK_INT(pg->cItems, 4);
    CHECK_STR(pg->pItems[0].pszName, L"Calculator");
    CHECK_STR(pg->pItems[1].pszName, L"Common Pad");
    CHECK_STR(pg->pItems[2].pszName, L"Notepad");
    CHECK_STR(pg->pItems[3].pszName, L"Paint");
    CHECK_STR(pg->pItems[1].pszPath, Fixture_Path(L"common\\Common Pad.lnk"));
}

/* Accessories exists for the user and for all users; it is one group. */
static void the_same_folder_in_both_start_menus_is_one_group(void)
{
    PMGROUP *pg;

    Scan();
    pg = Find(L"Accessories");

    CHECK(pg != NULL);
    if (pg == NULL)
        return;

    CHECK_INT(pg->cItems, 4);
    CHECK_STR(pg->pItems[0].pszName, L"Character Map");
    CHECK_STR(pg->pItems[3].pszName, L"Wordpad");
}

/* Found by ear: an installer had made the same shortcut for the user and for all users. */
static void a_shortcut_in_both_start_menus_is_one_item(void)
{
    PMGROUP *pg;
    int cSame = 0, cOther = 0;
    UINT i;

    /* PMShell has done this long before it reads the Start Menu. */
    CHECK(SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)));
    Model_Free(&s_model);
    Fixture_BuildStartMenu();
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Twice.lnk"), L"notepad.exe mine.txt"));
    CHECK(Shortcut_Create(Fixture_Path(L"common\\Twice.lnk"), L"notepad.exe"));
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Other.lnk"), L"notepad.exe"));
    CHECK(Shortcut_Create(Fixture_Path(L"common\\Other.lnk"), L"cmd.exe"));
    StartMenu_Scan(&s_model);
    pg = Find(L"Main");

    CHECK(pg != NULL);
    for (i = 0; pg != NULL && i < pg->cItems; i++)
    {
        cOther += lstrcmpW(pg->pItems[i].pszName, L"Other") == 0;
        if (lstrcmpW(pg->pItems[i].pszName, L"Twice") != 0)
            continue;
        cSame++;
        CHECK_STR(pg->pItems[i].pszPath, Fixture_Path(L"user\\Twice.lnk"));
    }
    CHECK_INT(cSame, 1);
    CHECK_INT(cOther, 2);
    CoUninitialize();
}

static void a_hidden_file_is_not_an_item(void)
{
    PMGROUP *pg;
    UINT i;

    Scan();
    pg = Find(L"Accessories");

    CHECK(pg != NULL);
    if (pg == NULL)
        return;

    for (i = 0; i < pg->cItems; i++)
        CHECK(StrStrIW(pg->pItems[i].pszName, L"desktop") == NULL);
}

/* Tools holds only the folder Deep: Deep is the group, named after both. */
static void a_folder_of_folders_is_no_group_but_its_folders_are(void)
{
    PMGROUP *pg;

    Scan();

    CHECK(Find(L"Tools") == NULL);

    pg = Find(L"Tools, Deep");
    CHECK(pg != NULL);
    if (pg == NULL)
        return;

    CHECK_STR(pg->pszRel, L"Tools\\Deep");
    CHECK_INT(pg->cItems, 1);
    CHECK_STR(pg->pItems[0].pszName, L"Probe");
}

/* A group the user has just made has nothing in it yet and must still show. */
static void an_empty_folder_is_an_empty_group(void)
{
    PMGROUP *pg;

    Scan();
    pg = Find(L"Empty");

    CHECK(pg != NULL);
    if (pg != NULL)
        CHECK_INT(pg->cItems, 0);
}

static void reading_one_group_again_picks_up_a_new_shortcut(void)
{
    PMGROUP *pg;

    Scan();
    pg = Find(L"Games");

    CHECK(pg != NULL);
    if (pg == NULL)
        return;

    CHECK(Fixture_MakeFile(L"user\\Games\\Chess.lnk"));
    StartMenu_RescanGroup(pg);

    CHECK_INT(pg->cItems, 3);
    CHECK_STR(pg->pItems[0].pszName, L"Chess");
}

/* Shared lives only in the Start Menu of all users; a copy goes to the user's own. */
static void the_users_folder_of_a_group_is_made_when_it_is_first_needed(void)
{
    WCHAR szFolder[MAX_PATH];
    PMGROUP *pg;

    Scan();
    pg = Find(L"Shared");

    CHECK(pg != NULL);
    if (pg == NULL)
        return;

    CHECK(!Fixture_Exists(L"user\\Shared"));
    CHECK(StartMenu_GetUserFolder(pg, szFolder, ARRAYSIZE(szFolder)));
    CHECK_STR(szFolder, Fixture_Path(L"user\\Shared"));
    CHECK(Fixture_Exists(L"user\\Shared"));
}

static void a_new_group_is_a_new_folder_in_the_users_start_menu(void)
{
    Scan();

    CHECK(StartMenu_CreateGroupFolder(L"Work"));
    CHECK(Fixture_Exists(L"user\\Work"));
    CHECK(!Fixture_Exists(L"common\\Work"));
}

/* As long as a path may be: there is no room to name what is in it. */
static void a_folder_whose_path_is_too_long_is_left_out(void)
{
    WCHAR szDeep[MAX_PATH + 8];
    WCHAR szLonger[MAX_PATH + 8];
    WCHAR szFound[MAX_PATH];
    const WCHAR *pszName;
    int cch;

    Scan();
    lstrcpyW(szDeep, L"\\\\?\\");
    lstrcatW(szDeep, Fixture_Path(L"user"));
    cch = lstrlenW(szDeep);
    szDeep[cch++] = L'\\';
    while (cch < 4 + MAX_PATH - 1)
        szDeep[cch++] = L'x';
    szDeep[cch] = L'\0';
    CHECK(CreateDirectoryW(szDeep, NULL));

    Model_Free(&s_model);
    StartMenu_Scan(&s_model);
    CHECK_INT(s_model.cGroups, 6);

    /* Cut short, a longer name would be this folder's, and a delete would hit it. */
    pszName = szDeep + 4 + lstrlenW(Fixture_Path(L"user")) + 1;
    CHECK(StartMenu_FindFolder(pszName, FALSE, szFound, ARRAYSIZE(szFound)));
    lstrcpyW(szLonger, pszName);
    lstrcatW(szLonger, L"xyz");
    CHECK(!StartMenu_FindFolder(szLonger, FALSE, szFound, ARRAYSIZE(szFound)));
    CHECK(RemoveDirectoryW(szDeep));
}

void Tests_StartMenu(void)
{
    Test_Suite("Reading the Start Menu");

    RUN(every_folder_is_a_group_and_main_comes_first);
    RUN(loose_shortcuts_of_both_start_menus_make_up_main);
    RUN(the_same_folder_in_both_start_menus_is_one_group);
    RUN(a_shortcut_in_both_start_menus_is_one_item);
    RUN(a_hidden_file_is_not_an_item);
    RUN(a_folder_of_folders_is_no_group_but_its_folders_are);
    RUN(an_empty_folder_is_an_empty_group);
    RUN(reading_one_group_again_picks_up_a_new_shortcut);
    RUN(the_users_folder_of_a_group_is_made_when_it_is_first_needed);
    RUN(a_new_group_is_a_new_folder_in_the_users_start_menu);
    RUN(a_folder_whose_path_is_too_long_is_left_out);

    Model_Free(&s_model);
}
