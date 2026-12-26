/*
 * TEST_SETTINGS.C
 *   What PMShell remembers between runs. The settings file used here is
 *   one in the folder of the test run, never the user's own.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "settings.h"

static void until_told_otherwise_main_is_open_and_the_rest_are_minimized(void)
{
    Settings_Load();
    Settings_ClearGroupStates();

    CHECK_INT(Settings_GetGroupState(L""), GS_NORMAL);
    CHECK_INT(Settings_GetGroupState(L"Games"), GS_MINIMIZED);
}

static void the_state_of_a_group_is_remembered(void)
{
    Settings_Load();
    Settings_ClearGroupStates();

    Settings_SetGroupState(L"Games", GS_MAXIMIZED);
    Settings_SetGroupState(L"", GS_MINIMIZED);
    Settings_SetGroupState(L"Tools\\Deep", GS_NORMAL);

    CHECK_INT(Settings_GetGroupState(L"Games"), GS_MAXIMIZED);
    CHECK_INT(Settings_GetGroupState(L""), GS_MINIMIZED);
    CHECK_INT(Settings_GetGroupState(L"Tools\\Deep"), GS_NORMAL);
}

/*
 * A folder named in Hungarian must come back as it went in. This fails
 * if the settings file is kept in the 8-bit code page, where ő and ű
 * turn into o and u or into question marks.
 */
static void a_group_name_with_any_letters_keeps_its_state(void)
{
    Settings_Load();
    Settings_ClearGroupStates();

    Settings_SetGroupState(L"Árvíztűrő tükörfúrógép", GS_NORMAL);
    Settings_SetGroupState(L"Arvizturo tukorfurogep", GS_MAXIMIZED);

    CHECK_INT(Settings_GetGroupState(L"Árvíztűrő tükörfúrógép"), GS_NORMAL);
    CHECK_INT(Settings_GetGroupState(L"Arvizturo tukorfurogep"), GS_MAXIMIZED);
}

static void the_settings_file_is_unicode(void)
{
    BYTE abStart[2] = { 0, 0 };
    DWORD cbRead = 0;
    HANDLE hFile;

    Settings_Load();
    Settings_SetGroupState(L"Games", GS_NORMAL);

    hFile = CreateFileW(Fixture_Path(L"pmshell.ini"), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

    CHECK(hFile != INVALID_HANDLE_VALUE);
    if (hFile == INVALID_HANDLE_VALUE)
        return;

    ReadFile(hFile, abStart, sizeof(abStart), &cbRead, NULL);
    CloseHandle(hFile);

    CHECK_INT(cbRead, 2);
    CHECK_INT(abStart[0], 0xFF);
    CHECK_INT(abStart[1], 0xFE);
}

static void forgetting_the_groups_forgets_them_all(void)
{
    Settings_Load();
    Settings_SetGroupState(L"Games", GS_MAXIMIZED);
    Settings_ClearGroupStates();

    CHECK_INT(Settings_GetGroupState(L"Games"), GS_MINIMIZED);
}

static void the_options_are_remembered(void)
{
    Settings_Load();

    g_settings.fMinOnRun = TRUE;
    g_settings.fSaveOnExit = FALSE;
    Settings_SaveOptions();

    g_settings.fMinOnRun = FALSE;
    g_settings.fSaveOnExit = TRUE;
    Settings_Load();

    CHECK(g_settings.fMinOnRun);
    CHECK(!g_settings.fSaveOnExit);

    /* Back to how a new user finds them, for the tests that follow. */
    g_settings.fMinOnRun = FALSE;
    g_settings.fSaveOnExit = TRUE;
    Settings_SaveOptions();
}

void Tests_Settings(void)
{
    Test_Suite("Settings");

    RUN(until_told_otherwise_main_is_open_and_the_rest_are_minimized);
    RUN(the_state_of_a_group_is_remembered);
    RUN(a_group_name_with_any_letters_keeps_its_state);
    RUN(the_settings_file_is_unicode);
    RUN(forgetting_the_groups_forgets_them_all);
    RUN(the_options_are_remembered);

    Settings_ClearGroupStates();
}
