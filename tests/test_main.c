/*
 * TEST_MAIN.C
 *   Runs every test of PMShell and reports. The program ends with 0 if
 *   all passed and with the number of failed tests otherwise, so that a
 *   build script can stop on a failure.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"

#include <stdio.h>

/* A test that takes longer than this is hung: most likely a box waits for an answer. */
#define HUNG_AFTER_MS   20000

static int   s_cTests;
static int   s_cFailedTests;
static int   s_cFailedChecks;       /* in the test that is running */
static const char *s_pszRunning;    /* its name, for the watchdog */
static volatile DWORD s_dwStarted;

/* Prints a wide string to the console as UTF-8. */
static void PrintWide(const WCHAR *psz)
{
    char szUtf8[1024];

    if (psz == NULL)
    {
        printf("(null)");
        return;
    }

    WideCharToMultiByte(CP_UTF8, 0, psz, -1, szUtf8, sizeof(szUtf8), NULL, NULL);
    szUtf8[sizeof(szUtf8) - 1] = '\0';
    printf("\"%s\"", szUtf8);
}

/* A test name reads as a sentence once its underscores are spaces. */
static void PrintName(const char *pszName)
{
    for (; *pszName != '\0'; pszName++)
        putchar(*pszName == '_' ? ' ' : *pszName);
}

/* What takes this long is most likely waiting for something, and the whole run with it. */
#define SLOW_MS         1500

static void TellIfSlow(const char *pszWhat, DWORD dwBegan)
{
    DWORD dwTook = GetTickCount() - dwBegan;

    if (dwTook < SLOW_MS)
        return;

    printf("slow ");
    PrintName(pszWhat);
    printf(": %lu ms\n", (unsigned long)dwTook);
}

static void ReportFailure(const char *pszFile, int nLine)
{
    if (s_cFailedChecks++ == 0)
    {
        printf("FAIL ");
        PrintName(s_pszRunning);
        printf("\n");
    }

    printf("     %s(%d): ", pszFile, nLine);
}

void Test_Suite(const char *pszTitle)
{
    printf("\n%s\n", pszTitle);
}

void Test_Run(const char *pszName, void (*pfnTest)(void))
{
    s_pszRunning = pszName;
    s_cFailedChecks = 0;
    s_dwStarted = GetTickCount();
    s_cTests++;

    pfnTest();

    if (s_cFailedChecks == 0)
    {
        printf("ok   ");
        PrintName(pszName);
        printf("\n");
    }
    else
    {
        s_cFailedTests++;
    }

    TellIfSlow(pszName, s_dwStarted);
    fflush(stdout);
    s_pszRunning = NULL;
}

void Test_Check(BOOL fHolds, const char *pszWhat, const char *pszFile, int nLine)
{
    if (fHolds)
        return;

    ReportFailure(pszFile, nLine);
    printf("not true: %s\n", pszWhat);
}

void Test_CheckStr(const WCHAR *pszActual, const WCHAR *pszExpected, const char *pszWhat, const char *pszFile, int nLine)
{
    if (pszActual != NULL && pszExpected != NULL && lstrcmpW(pszActual, pszExpected) == 0)
        return;

    ReportFailure(pszFile, nLine);
    printf("%s is ", pszWhat);
    PrintWide(pszActual);
    printf(", expected ");
    PrintWide(pszExpected);
    printf("\n");
}

void Test_CheckInt(long nActual, long nExpected, const char *pszWhat, const char *pszFile, int nLine)
{
    if (nActual == nExpected)
        return;

    ReportFailure(pszFile, nLine);
    printf("%s is %ld, expected %ld\n", pszWhat, nActual, nExpected);
}

int Test_Summary(void)
{
    printf("\n%d tests, %d failed\n", s_cTests, s_cFailedTests);
    return s_cFailedTests;
}

/*
 * Ends the run if one test stands still. Without this a message box on
 * the hidden desktop, which nobody can see or answer, would keep the
 * tests waiting for ever.
 */
static DWORD WINAPI Watchdog(LPVOID pvUnused)
{
    (void)pvUnused;

    for (;;)
    {
        const char *pszRunning = s_pszRunning;

        Sleep(500);

        if (pszRunning != NULL && pszRunning == s_pszRunning &&
            GetTickCount() - s_dwStarted > HUNG_AFTER_MS)
        {
            printf("HUNG ");
            PrintName(pszRunning);
            printf("\n     no answer for %d seconds; the tests are stopped\n", HUNG_AFTER_MS / 1000);
            fflush(stdout);
            ExitProcess(99);
        }
    }
}

static void PrintUsage(void)
{
    printf(
        "Runs the tests of PMShell.\n"
        "\n"
        "  pmshell_tests [--work FOLDER] [--keep] [--part N M]\n"
        "\n"
        "  --work FOLDER  Where the tests may work. They make one folder of their\n"
        "                 own inside it, with a Start Menu and a settings file for\n"
        "                 PMShell to use, and write nowhere else. Without this\n"
        "                 they use the temp folder of the system.\n"
        "  --keep         Leave that folder in place afterwards, to look at.\n"
        "  --part N M     Only part N of M, from 1 on, so that M of these can run at\n"
        "                 the same time. Only all of them together are every test.\n"
        "\n"
        "The program ends with 0 if every test passed, with the number of failed\n"
        "tests otherwise, with 98 if it could not set itself up and with 99 if a\n"
        "test hung.\n");
}

/* What was asked on the command line. */
typedef struct OPTIONS {
    const WCHAR *pszWorkDir;
    BOOL         fKeep;
    int          nPart;             /* from 1 on */
    int          cParts;
    BOOL         fHelp;
    BOOL         fBad;
} OPTIONS;

static void ReadOptions(int cArgs, WCHAR **ppszArgs, OPTIONS *pOptions)
{
    int i;

    ZeroMemory(pOptions, sizeof(*pOptions));
    pOptions->nPart = pOptions->cParts = 1;

    for (i = 1; i < cArgs; i++)
    {
        if (lstrcmpiW(ppszArgs[i], L"--work") == 0 && i + 1 < cArgs)
            pOptions->pszWorkDir = ppszArgs[++i];
        else if (lstrcmpiW(ppszArgs[i], L"--keep") == 0)
            pOptions->fKeep = TRUE;
        else if (lstrcmpiW(ppszArgs[i], L"--part") == 0 && i + 2 < cArgs)
        {
            pOptions->nPart = _wtoi(ppszArgs[++i]);
            pOptions->cParts = _wtoi(ppszArgs[++i]);
            pOptions->fBad |= pOptions->nPart < 1 || pOptions->nPart > pOptions->cParts;
        }
        else if (lstrcmpiW(ppszArgs[i], L"--help") == 0 || lstrcmpW(ppszArgs[i], L"/?") == 0)
            pOptions->fHelp = TRUE;
        else
            pOptions->fBad = TRUE;
    }
}

/* The first ones are plain logic, and need no window. */
#define PLAIN_SUITES    4

static void (*const c_aSuites[])(void) = {
    Tests_Util,
    Tests_Model,
    Tests_StartMenu,
    Tests_Settings,
    Tests_Lists,
    Tests_Groups,
    Tests_GroupOrder,
    Tests_Looks,
    Tests_Search,
    Tests_FindSettings,
    Tests_Apps,
    Tests_Toolbar,
    Tests_Help,
    Tests_WinKey,
    Tests_MediaKeys,
    Tests_Screens,
    Tests_ShortcutKeys,
    Tests_NumberKeys,
    Tests_Status,
    Tests_InputPanel,
    Tests_Follow,
    Tests_WinX,
    Tests_Desktop,
    Tests_ExitWin,
    Tests_SettingsDlg,
    Tests_Shell,
    Tests_Switcher,
    Tests_Tray,
    Tests_OpenReg,
    Tests_FolderTalk,
    Tests_Update,
    Tests_Wifi,
    Tests_Desks,
    Tests_Items,
    Tests_Workspaces,
    Tests_Exchange,
};

/*
 * No input method for the tests. Each change of focus would go through what
 * all programs of the session share, and runs side by side wait for each other.
 */
static void DoWithoutInputMethod(void)
{
    typedef BOOL (WINAPI *PFNDISABLEIME)(DWORD idThread);
    PFNDISABLEIME pfnDisable = (PFNDISABLEIME)(void *)GetProcAddress(LoadLibraryW(L"imm32.dll"), "ImmDisableIME");

    if (pfnDisable != NULL)
        pfnDisable((DWORD)-1);
}

int main(void)
{
    OPTIONS options;
    WCHAR **ppszArgs;
    int cArgs;
    DWORD dwBegan;
    int cFailed;
    int i;

    SetConsoleOutputCP(CP_UTF8);
    DoWithoutInputMethod();

    /* The command line as Windows has it, so that a folder may have any letters. */
    ppszArgs = CommandLineToArgvW(GetCommandLineW(), &cArgs);
    if (ppszArgs == NULL)
        return 98;

    ReadOptions(cArgs, ppszArgs, &options);
    if (options.fHelp || options.fBad)
    {
        PrintUsage();
        return options.fBad ? 98 : 0;
    }

    CloseHandle(CreateThread(NULL, 0, Watchdog, NULL, 0, NULL));
    dwBegan = GetTickCount();

    if (!Fixture_Begin(options.pszWorkDir))
    {
        printf("The tests could not set themselves up: %s\n", Fixture_WhyNot());
        return 98;
    }

    TellIfSlow("setting up", dwBegan);
    printf("Working in ");
    PrintWide(Fixture_Folder());
    printf("\n");

    for (i = 0; i < (int)ARRAYSIZE(c_aSuites); i++)
    {
        /* From there on the program itself, driven by its keys on a desktop nobody sees. */
        if (i == PLAIN_SUITES)
            dwBegan = GetTickCount();
        if (i == PLAIN_SUITES && !Fixture_StartApp())
        {
            printf("PMShell could not be started for the tests: %s\n", Fixture_WhyNot());
            Fixture_End(options.fKeep);
            return 98;
        }

        if (i == PLAIN_SUITES)
            TellIfSlow("starting PMShell", dwBegan);

        if (i % options.cParts == options.nPart - 1)
            c_aSuites[i]();
    }

    cFailed = Test_Summary();
    dwBegan = GetTickCount();
    Fixture_End(options.fKeep);
    TellIfSlow("ending", dwBegan);
    return cFailed;
}
