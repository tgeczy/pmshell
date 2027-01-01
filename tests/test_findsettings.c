/*
 * TEST_FINDSETTINGS.C
 *   The settings of Windows among the results of Find.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "search.h"
#include "setfind.h"
#include "setmodern.h"
#include "settings.h"
#include "util.h"

/* ---- Reading the file ---- */

static BOOL TakeAsItIs(const WCHAR *pszName, WCHAR *pszOut, UINT cchOut)
{
    Str_Copy(pszOut, cchOut, pszName);
    return TRUE;
}

#define GUARD   0x10000     /* a whole number of pages */

#define ENTRY(page, ids, name, words) \
    "<SearchableContent><Path><PageID>" page "</PageID><PolicyIds>" ids "</PolicyIds></Path>" \
    "<Description>" name "</Description><HighKeywords>" words "</HighKeywords></SearchableContent>"

/* The page is the right one, and whatever else such a file holds does no harm: it is not ours. */
static void the_settings_of_windows_11_are_read_from_their_file_and_nonsense_is_passed_over(void)
{
    static const char c_szText[] =
        "<?xml version=\"1.0\"?><PCSettings>"
        ENTRY("SettingsPageAudio", "apps-volume;sound;sound-devices;sound-properties", "Sound &amp; volume",
            "Loud;noise")
        ENTRY("SettingsPageOtherUsers", "assignedaccess;otherusers", "Other people", "family")
        ENTRY("SettingsPageAudio", "sound", "sound &amp; VOLUME", "twice")
        ENTRY("SettingsPageBad", "x&quot; /run;../../evil", "No address", "")
        ENTRY("SettingsPageEmpty", "display", "", "no name")
        "<SearchableContent><Description>No page</Description></SearchableContent>"
        "<SearchableContent><Path><PageID>P</PageID><PolicyIds>cut";
    SETLIST *psl = Mem_Alloc(sizeof(*psl));
    char *pLong = Mem_Alloc(20000);
    const SETTING *ps;
    char *pPages = VirtualAlloc(NULL, 2 * GUARD, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    DWORD dwOld;
    UINT cb;

    /* Cut off at every place, with memory behind it that nobody may read. */
    CHECK(pPages != NULL && sizeof(c_szText) < GUARD && VirtualProtect(pPages + GUARD, GUARD, PAGE_NOACCESS, &dwOld));
    for (cb = 0; pPages != NULL && cb < sizeof(c_szText); cb++)
    {
        SETLIST *pslCut = Mem_Alloc(sizeof(*pslCut));

        CopyMemory(pPages + GUARD - cb, c_szText, cb);
        SetModern_ReadText(pslCut, pPages + GUARD - cb, cb, TakeAsItIs);
        SetList_Free(pslCut);
    }
    VirtualFree(pPages, 0, MEM_RELEASE);

    SetModern_ReadText(psl, c_szText, sizeof(c_szText) - 1, TakeAsItIs);
    CHECK_INT(psl->c, 2);
    CHECK_STR(psl->pps[0]->pszName, L"Other people");
    CHECK_STR(psl->pps[0]->pszPath, L"ms-settings:otherusers");
    CHECK_STR(psl->pps[1]->pszName, L"Sound & volume");
    CHECK_STR(psl->pps[1]->pszPath, L"ms-settings:sound");

    ps = psl->pps[1];
    CHECK_INT(SetList_Rank(ps, L"sou"), 0);
    CHECK_INT(SetList_Rank(ps, L"vol"), 1);
    CHECK_INT(SetList_Rank(ps, L"olum"), 2);
    CHECK_INT(SetList_Rank(ps, L"noise sound"), 3);
    CHECK_INT(SetList_Rank(ps, L"oise"), SETRANK_NONE);

    /* A name without an end to speak of. */
    lstrcpyA(pLong, "<SearchableContent><Path><PageID>P</PageID><PolicyIds>long</PolicyIds></Path><Description>");
    FillMemory(pLong + lstrlenA(pLong), 15000, 'a');
    lstrcatA(pLong, "</Description></SearchableContent>");
    SetModern_ReadText(psl, pLong, (UINT)lstrlenA(pLong), TakeAsItIs);
    CHECK_INT(psl->c, 2);

    Mem_Free(pLong);
    SetList_Free(psl);
}

/* ---- In the Find box ---- */

static void WaitForSettings(void)
{
    int i;

    for (i = 0; i < 300 && SetFind_IsReading(); i++)
    {
        Sleep(10);
        Pump();
    }
    CHECK(!SetFind_IsReading());
}

static void LookInSettings(int cSettings)
{
    Fixture_Reset();
    g_settings.nFindIn = FINDIN_ALL;
    Search_OnLooksIn();
    g_outside.cSettings = cSettings;
}

/* The programs are there at once; the settings come around them, and the user stays where they are. */
static void late_settings_come_below_the_programs_and_nothing_moves(void)
{
    LookInSettings(14);
    g_outside.hSettingsGate = CreateEventW(NULL, TRUE, FALSE, NULL);
    Key('F', WITH_CTRL);
    CHECK_STR(AccessibleName(GetDlgItem(g_hwndFrame, IDC_FINDTEXT)), L"Find a program or setting");
    Type(L"note");
    Key(VK_DOWN, 0);
    Key(VK_DOWN, 0);
    CHECK_INT(ListCount(Results()), 3);
    CHECK_STR(SelectedItem(), L"Notes Helper, Accessories");

    SetEvent(g_outside.hSettingsGate);
    WaitForSettings();
    CHECK_INT(ListCount(Results()), 1 + 3 + 1 + 12);
    CHECK_STR(ListItem(Results(), 0), L"Programs (3)");
    CHECK_STR(ListItem(Results(), 4), L"Settings (14), 12 shown");
    CHECK_STR(ListItem(Results(), 5), L"Note setting 01, setting");
    CHECK_STR(SelectedItem(), L"Notes Helper, Accessories");
    CHECK_STR(Focus(), L"list of results");

    /* Enter on the line: all of them, and Escape goes back to the line. */
    Key(VK_DOWN, 0);
    Key(VK_DOWN, 0);
    CHECK_STR(SelectedItem(), L"Settings (14), 12 shown");
    Key(VK_DELETE, 0);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(g_outside.cFileOperations, 0);
    Key(VK_RETURN, 0);
    CHECK_INT(ListCount(Results()), 1 + 14);
    CHECK_STR(SelectedItem(), L"Note setting 01, setting");
    Key(VK_RETURN, 0);
    CHECK_STR(g_outside.szLaunched, L"::{test}\\1");
    Key(VK_ESCAPE, 0);
    CHECK_STR(SelectedItem(), L"Settings (14), 12 shown");
    Key(VK_RIGHT, 0);
    Key(VK_RIGHT, 0);
    Key(VK_RETURN, 0);
    CHECK_STR(g_outside.szLaunched, L"ms-settings:note-2");

    CloseHandle(g_outside.hSettingsGate);
    g_outside.hSettingsGate = NULL;
}

static void SettingsComeNow(void)
{
    SetEvent(g_outside.hSettingsGate);
    WaitForSettings();
}

/* The question is about one of the results: they stay where they are until it is answered. */
static void settings_that_come_while_a_question_is_open_move_nothing(void)
{
    LookInSettings(3);
    g_outside.hSettingsGate = CreateEventW(NULL, TRUE, FALSE, NULL);
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_DOWN, 0);
    Key(VK_DOWN, 0);
    CHECK_STR(SelectedItem(), L"Notes Helper, Accessories");
    CHECK(Fixture_Exists(L"user\\Main\\Notepad.lnk") || Fixture_Exists(L"user\\Notepad.lnk"));

    g_outside.pfnOnMessage = SettingsComeNow;
    Key(VK_DELETE, 0);
    CHECK_INT(g_outside.cFileOperations, 1);
    CHECK(StrStrW(g_outside.szMessage, L"Notes Helper") != NULL);
    CHECK(!Fixture_Exists(L"user\\Accessories\\Notes Helper.lnk") && !Fixture_Exists(L"common\\Accessories\\Notes Helper.lnk"));
    CHECK(Fixture_Exists(L"user\\Main\\Notepad.lnk") || Fixture_Exists(L"user\\Notepad.lnk"));

    CloseHandle(g_outside.hSettingsGate);
    g_outside.hSettingsGate = NULL;
    Fixture_Reset();
}

static void enter_in_the_box_starts_a_program_first_and_a_setting_only_if_no_program_fits(void)
{
    LookInSettings(2);
    Key('F', WITH_CTRL);
    WaitForSettings();
    Type(L"note");
    Search_OnTimer(IDT_FINDSTATUS);
    CHECK_STR(FindBoxStatus(), L"Notepad, Main, 1 of 3, 2 settings");
    Key(VK_RETURN, 0);
    CHECK(StrStrW(g_outside.szLaunched, L"Notepad.lnk") != NULL);
    Key(VK_DOWN, 0);
    CHECK_STR(SelectedItem(), L"Notepad, Main");
    Key(VK_ESCAPE, 0);

    /* By another word than its name, and before the settings are there: it waits for them. */
    LookInSettings(2);
    g_outside.hSettingsGate = CreateEventW(NULL, TRUE, FALSE, NULL);
    Key('F', WITH_CTRL);
    Type(L"blue");
    Search_OnTimer(IDT_FINDSTATUS);
    CHECK_STR(FindBoxStatus(), L"");
    Key(VK_RETURN, 0);
    CHECK_INT(g_outside.cMessages, 0);
    SetEvent(g_outside.hSettingsGate);
    WaitForSettings();
    CHECK_STR(FindBoxStatus(), L"Note setting 01, setting, 1 of 2");
    CHECK_INT(g_outside.cLaunches, 1);
    CHECK_STR(g_outside.szLaunched, L"::{test}\\1");
    CHECK_INT(g_outside.cMessages, 0);
    CloseHandle(g_outside.hSettingsGate);
    g_outside.hSettingsGate = NULL;
}

void Tests_FindSettings(void)
{
    Test_Suite("Find, settings of Windows");

    RUN(the_settings_of_windows_11_are_read_from_their_file_and_nonsense_is_passed_over);
    RUN(late_settings_come_below_the_programs_and_nothing_moves);
    RUN(settings_that_come_while_a_question_is_open_move_nothing);
    RUN(enter_in_the_box_starts_a_program_first_and_a_setting_only_if_no_program_fits);
}
