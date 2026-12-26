/*
 * TEST_UTIL.C
 *   The small helpers: strings, paths, names, command lines.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "util.h"

static void a_copy_that_does_not_fit_is_cut_short_and_still_ends(void)
{
    WCHAR szSmall[4] = L"???";

    Str_Copy(szSmall, ARRAYSIZE(szSmall), L"Notepad");
    CHECK_STR(szSmall, L"Not");
}

static void appending_never_writes_past_the_buffer(void)
{
    WCHAR szSmall[8] = L"Note";

    Str_Cat(szSmall, ARRAYSIZE(szSmall), L"pad and more");
    CHECK_STR(szSmall, L"Notepad");

    Str_Cat(szSmall, ARRAYSIZE(szSmall), L"!");
    CHECK_STR(szSmall, L"Notepad");
}

static void joining_a_path_puts_one_backslash_between(void)
{
    WCHAR szPath[MAX_PATH];

    Path_Join(szPath, ARRAYSIZE(szPath), L"folder", L"file.lnk");
    CHECK_STR(szPath, L"folder\\file.lnk");

    Path_Join(szPath, ARRAYSIZE(szPath), L"folder\\", L"file.lnk");
    CHECK_STR(szPath, L"folder\\file.lnk");
}

static void joining_with_an_empty_part_adds_no_backslash(void)
{
    WCHAR szPath[MAX_PATH];

    Path_Join(szPath, ARRAYSIZE(szPath), L"folder", L"");
    CHECK_STR(szPath, L"folder");

    Path_Join(szPath, ARRAYSIZE(szPath), L"", L"Games");
    CHECK_STR(szPath, L"Games");
}

static void a_name_is_trimmed_and_then_accepted(void)
{
    WCHAR szName[32] = L"  My Group \t";

    CHECK(Path_IsValidName(szName));
    CHECK_STR(szName, L"My Group");
}

static void a_name_that_cannot_be_a_folder_is_refused(void)
{
    WCHAR szEmpty[8] = L"   ";
    WCHAR szSlash[8] = L"a/b";
    WCHAR szColon[8] = L"a:b";
    WCHAR szStar[8] = L"a*";
    WCHAR szQuote[8] = L"a\"b";
    WCHAR szDot[8] = L"name.";
    WCHAR szFine[16] = L"Árvíztűrő 2";

    CHECK(!Path_IsValidName(szEmpty));
    CHECK(!Path_IsValidName(szSlash));
    CHECK(!Path_IsValidName(szColon));
    CHECK(!Path_IsValidName(szStar));
    CHECK(!Path_IsValidName(szQuote));
    CHECK(!Path_IsValidName(szDot));
    CHECK(Path_IsValidName(szFine));
}

static void a_command_line_splits_into_program_and_arguments(void)
{
    WCHAR szProgram[MAX_PATH];
    const WCHAR *pszArgs;

    pszArgs = Path_SplitCommand(L"no-such-program.exe /a file.txt", szProgram, ARRAYSIZE(szProgram));
    CHECK_STR(szProgram, L"no-such-program.exe");
    CHECK_STR(pszArgs, L"/a file.txt");
}

static void quotes_around_the_program_are_taken_off(void)
{
    WCHAR szProgram[MAX_PATH];
    const WCHAR *pszArgs;

    pszArgs = Path_SplitCommand(L"\"no such folder\\tool.exe\" --fast", szProgram, ARRAYSIZE(szProgram));
    CHECK_STR(szProgram, L"no such folder\\tool.exe");
    CHECK_STR(pszArgs, L"--fast");
}

static void a_command_line_with_no_arguments_has_none(void)
{
    WCHAR szProgram[MAX_PATH];

    CHECK_STR(Path_SplitCommand(L"no-such-program.exe", szProgram, ARRAYSIZE(szProgram)), L"");
    CHECK_STR(szProgram, L"no-such-program.exe");
}

/* "C:\Program Files\x.exe" typed without quotes must not be cut at the space. */
static void an_existing_file_with_spaces_is_all_program_without_quotes(void)
{
    WCHAR szFile[MAX_PATH];
    WCHAR szProgram[MAX_PATH];

    CHECK(Fixture_MakeFile(L"a program with spaces.exe"));
    Str_Copy(szFile, ARRAYSIZE(szFile), Fixture_Path(L"a program with spaces.exe"));

    CHECK_STR(Path_SplitCommand(szFile, szProgram, ARRAYSIZE(szProgram)), L"");
    CHECK_STR(szProgram, szFile);

    DeleteFileW(szFile);
}

void Tests_Util(void)
{
    Test_Suite("Strings, paths and names");

    RUN(a_copy_that_does_not_fit_is_cut_short_and_still_ends);
    RUN(appending_never_writes_past_the_buffer);
    RUN(joining_a_path_puts_one_backslash_between);
    RUN(joining_with_an_empty_part_adds_no_backslash);
    RUN(a_name_is_trimmed_and_then_accepted);
    RUN(a_name_that_cannot_be_a_folder_is_refused);
    RUN(a_command_line_splits_into_program_and_arguments);
    RUN(quotes_around_the_program_are_taken_off);
    RUN(a_command_line_with_no_arguments_has_none);
    RUN(an_existing_file_with_spaces_is_all_program_without_quotes);
}
