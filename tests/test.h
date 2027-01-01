/*
 * TEST.H
 *   The whole test framework: run a test, check a condition, compare two
 *   values. PMShell needs no library, and neither do its tests.
 *
 *   A test is a function with no arguments whose name says what must be
 *   true, in words: enter_starts_the_selected_item. It is run with RUN
 *   and reports through the CHECK macros. A failed check does not stop
 *   the test; every failure is printed with its file and line.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "pmshell.h"

/* Runs one test and prints "ok" or "FAIL" with its name. */
#define RUN(fnTest)                 Test_Run(#fnTest, fnTest)

/* The condition must hold. */
#define CHECK(condition)            Test_Check((condition) ? TRUE : FALSE, #condition, __FILE__, __LINE__)

/* Two strings must be the same, letter for letter. */
#define CHECK_STR(actual, expected) Test_CheckStr((actual), (expected), #actual, __FILE__, __LINE__)

/* Two whole numbers must be the same. */
#define CHECK_INT(actual, expected) Test_CheckInt((long)(actual), (long)(expected), #actual, __FILE__, __LINE__)

void Test_Run(const char *pszName, void (*pfnTest)(void));
void Test_Check(BOOL fHolds, const char *pszWhat, const char *pszFile, int nLine);
void Test_CheckStr(const WCHAR *pszActual, const WCHAR *pszExpected, const char *pszWhat, const char *pszFile, int nLine);
void Test_CheckInt(long nActual, long nExpected, const char *pszWhat, const char *pszFile, int nLine);

/* Prints a heading before a group of tests. */
void Test_Suite(const char *pszTitle);

/* Prints the totals; returns the number of tests that failed. */
int  Test_Summary(void);

/* The suites, one per file. */
void Tests_Util(void);
void Tests_Model(void);
void Tests_StartMenu(void);
void Tests_Settings(void);
void Tests_Lists(void);
void Tests_Groups(void);
void Tests_GroupOrder(void);
void Tests_Looks(void);
void Tests_Items(void);
void Tests_Workspaces(void);
void Tests_Exchange(void);
void Tests_Search(void);
void Tests_FindSettings(void);
void Tests_Apps(void);
void Tests_Toolbar(void);
void Tests_Help(void);
void Tests_WinKey(void);
void Tests_MediaKeys(void);
void Tests_Screens(void);
void Tests_ShortcutKeys(void);
void Tests_NumberKeys(void);
void Tests_Status(void);
void Tests_Wifi(void);
void Tests_Desks(void);
void Tests_InputPanel(void);
void Tests_Follow(void);
void Tests_WinX(void);
void Tests_Desktop(void);
void Tests_ExitWin(void);
void Tests_SettingsDlg(void);
void Tests_Shell(void);
void Tests_Switcher(void);
void Tests_Tray(void);
void Tests_OpenReg(void);
void Tests_FolderTalk(void);
void Tests_Update(void);
