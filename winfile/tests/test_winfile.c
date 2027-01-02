/*
 * TEST_WINFILE.C
 *   Does File Manager have something to say to a screen reader?
 *
 *   The real winfile.exe is started on a desktop nobody sees. The tests
 *   press its keys by posting messages, and ask it for names from
 *   outside, through Active Accessibility, the way a screen reader does.
 *
 *   It is given a folder of its own to show and to keep its settings in,
 *   inside the folder named on the command line. The user's own files
 *   and settings are never touched.
 *
 *       winfile_tests.exe --exe winfile.exe --work FOLDER [--show] [--seen] [--only PART_OF_A_NAME]
 *
 *   --show prints what is said on the way.
 *   --seen opens a window that is seen, too: only where nobody sits, and Explorer or Windows 10 or newer is there.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#define COBJMACROS

/* What takes the place of inet_ntoa and gethostbyname is not in Windows XP. */
#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include <winsock2.h>
#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <oleacc.h>
#include <stdio.h>

#include "../src/res.h"
#include "../src/wfenlarge.h"

#define IDC_TREELIST    3           /* IDCW_TREELISTBOX in winfile.h */
#define IDC_FILELIST    6           /* IDCW_LISTBOX in winfile.h */
#define IDC_HEADS       7           /* IDCW_HEADS in winfile.h */
#define WAIT_MS         10000
#define TEXT_CCH        1024
#define TEXT_BUFFERS    8

static WCHAR s_szRoot[MAX_PATH];
static WCHAR s_szExe[MAX_PATH];
static PROCESS_INFORMATION s_pi;
static HWND  s_hwndFrame;
static BOOL  s_fShow;
static BOOL  s_fSeen;
static char  s_szOnly[64];
static const char *s_pszOnly;
static int   s_cChecks, s_cFailed;
static DWORD s_idSecond;    /* the other File Manager of a test */

/* ---- Checking ---- */

static void Check(BOOL fHolds, const char *pszWhat, int nLine)
{
    s_cChecks++;
    if (fHolds)
        return;

    s_cFailed++;
    printf("  FAIL line %d: %s\n", nLine, pszWhat);
}

static void CheckStr(const WCHAR *pszActual, const WCHAR *pszExpected, const char *pszWhat, int nLine)
{
    s_cChecks++;
    if (lstrcmpW(pszActual, pszExpected) == 0)
        return;

    s_cFailed++;
    printf("  FAIL line %d: %s is \"%ls\", not \"%ls\"\n", nLine, pszWhat, pszActual, pszExpected);
}

#define CHECK(f)            Check((f) != 0, #f, __LINE__)
#define CHECK_STR(a, b)     CheckStr((a), (b), #a, __LINE__)

/* ---- Helpers ---- */

static WCHAR *NextBuffer(void)
{
    static WCHAR s_szBuffers[TEXT_BUFFERS][TEXT_CCH];
    static UINT s_iNext;
    WCHAR *psz = s_szBuffers[s_iNext++ % TEXT_BUFFERS];

    psz[0] = L'\0';
    return psz;
}

static const WCHAR *InRoot(const WCHAR *pszRelative)
{
    WCHAR *psz = NextBuffer();

    wnsprintfW(psz, MAX_PATH, L"%s\\%s", s_szRoot, pszRelative);
    return psz;
}

static const WCHAR *IniFile(void)
{
    return InRoot(L"settings\\Microsoft\\WinFile\\winfile.ini");
}

static void MakeFile(const WCHAR *pszRelative, const char *pszText)
{
    DWORD cb;
    HANDLE hFile = CreateFileW(InRoot(pszRelative), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);

    if (hFile != INVALID_HANDLE_VALUE)
    {
        WriteFile(hFile, pszText, (DWORD)lstrlenA(pszText), &cb, NULL);
        CloseHandle(hFile);
    }
}

static void RemoveTree(const WCHAR *pszDir)
{
    WCHAR szPath[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;

    wnsprintfW(szPath, MAX_PATH, L"%s\\*", pszDir);
    hFind = FindFirstFileW(szPath, &fd);
    if (hFind != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (lstrcmpW(fd.cFileName, L".") == 0 || lstrcmpW(fd.cFileName, L"..") == 0)
                continue;
            wnsprintfW(szPath, MAX_PATH, L"%s\\%s", pszDir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                RemoveTree(szPath);
            else
                DeleteFileW(szPath);
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }
    RemoveDirectoryW(pszDir);
}

/* ---- Finding our way about ---- */

/* Lets File Manager finish what it was sent; it answers a sent message only then. */
static void Settle(void)
{
    DWORD_PTR dwResult;
    int i;

    for (i = 0; i < 3; i++)
    {
        SendMessageTimeoutW(s_hwndFrame, WM_NULL, 0, 0, SMTO_NORMAL, WAIT_MS, &dwResult);
        WaitForInputIdle(s_pi.hProcess, 1000);
        Sleep(60);
    }
}

static HWND FocusWindow(void)
{
    GUITHREADINFO gti;

    gti.cbSize = sizeof(gti);
    return GetGUIThreadInfo(s_pi.dwThreadId, &gti) ? gti.hwndFocus : NULL;
}

typedef struct FINDCHILD { int id; HWND hwnd; } FINDCHILD;

static BOOL CALLBACK FindChildProc(HWND hwnd, LPARAM lParam)
{
    FINDCHILD *pfc = (FINDCHILD *)lParam;
    WCHAR szClass[64];

    GetClassNameW(hwnd, szClass, 64);
    if (GetDlgCtrlID(hwnd) == pfc->id && StrStrIW(szClass, L"ListBox") != NULL && IsWindowVisible(hwnd))
    {
        pfc->hwnd = hwnd;
        return FALSE;
    }
    return TRUE;
}

static HWND FindList(int id)
{
    FINDCHILD fc;

    fc.id = id;
    fc.hwnd = NULL;
    EnumChildWindows(s_hwndFrame, FindChildProc, (LPARAM)&fc);
    return fc.hwnd;
}

/*
 * A Shift that the user presses while the tests run is seen here too, and
 * its release is not: it made Shift+Tab of every Tab that came after. So
 * the keys are all let go for as long as this one is on its way.
 */
static void Key(UINT vkKey)
{
    HWND hwnd = FocusWindow();
    LPARAM lParam = 1 | ((LPARAM)MapVirtualKeyW(vkKey, 0) << 16);
    BOOL fAttached = AttachThreadInput(GetCurrentThreadId(), s_pi.dwThreadId, TRUE);
    BYTE abKeys[256];

    ZeroMemory(abKeys, sizeof(abKeys));
    SetKeyboardState(abKeys);
    PostMessageW(hwnd ? hwnd : s_hwndFrame, WM_KEYDOWN, vkKey, lParam);
    PostMessageW(hwnd ? hwnd : s_hwndFrame, WM_KEYUP, vkKey, lParam | ((LPARAM)3 << 30));
    Settle();
    if (fAttached)
        AttachThreadInput(GetCurrentThreadId(), s_pi.dwThreadId, FALSE);
}

/* Shift held down for File Manager only, for as long as the function runs. */
static void WithShift(void (*pfn)(void))
{
    BOOL fAttached = AttachThreadInput(GetCurrentThreadId(), s_pi.dwThreadId, TRUE);
    BYTE abKeys[256];

    ZeroMemory(abKeys, sizeof(abKeys));
    abKeys[VK_SHIFT] = 0x80;
    SetKeyboardState(abKeys);
    pfn();
    abKeys[VK_SHIFT] = 0;
    SetKeyboardState(abKeys);
    if (fAttached)
        AttachThreadInput(GetCurrentThreadId(), s_pi.dwThreadId, FALSE);
}

/* Ctrl and a letter, for File Manager only. */
static void CtrlKey(UINT vkKey)
{
    HWND hwnd = FocusWindow();
    BOOL fAttached = AttachThreadInput(GetCurrentThreadId(), s_pi.dwThreadId, TRUE);
    BYTE abKeys[256];

    ZeroMemory(abKeys, sizeof(abKeys));
    abKeys[VK_CONTROL] = 0x80;
    SetKeyboardState(abKeys);
    PostMessageW(hwnd, WM_KEYDOWN, vkKey, 1);
    Settle();
    abKeys[VK_CONTROL] = 0;
    SetKeyboardState(abKeys);
    PostMessageW(hwnd, WM_KEYUP, vkKey, 1 | ((LPARAM)3 << 30));
    if (fAttached)
        AttachThreadInput(GetCurrentThreadId(), s_pi.dwThreadId, FALSE);
}

/* Tab until the keyboard is there. */
static void GoTo(HWND hwnd)
{
    int i;

    for (i = 0; i < 4 && FocusWindow() != hwnd; i++)
        Key(VK_TAB);
    CHECK(FocusWindow() == hwnd);
}

static void Command(UINT id)
{
    PostMessageW(s_hwndFrame, WM_COMMAND, id, 0);
    Settle();
}

/* ---- What a screen reader is told ---- */

static IAccessible *Accessible(HWND hwnd)
{
    IAccessible *pacc = NULL;

    if (hwnd == NULL || FAILED(AccessibleObjectFromWindow(hwnd, (DWORD)OBJID_CLIENT, &IID_IAccessible, (void **)&pacc)))
        return NULL;
    return pacc;
}

static const WCHAR *NameOf(HWND hwnd, int idChild)
{
    WCHAR *pszName = NextBuffer();
    IAccessible *pacc = Accessible(hwnd);
    VARIANT var;
    BSTR bstr = NULL;

    if (pacc == NULL)
        return L"(no object)";

    var.vt = VT_I4;
    var.lVal = idChild;
    if (SUCCEEDED(IAccessible_get_accName(pacc, var, &bstr)) && bstr != NULL)
    {
        lstrcpynW(pszName, bstr, TEXT_CCH);
        SysFreeString(bstr);
    }
    IAccessible_Release(pacc);
    return pszName;
}

static long RoleOf(HWND hwnd, int idChild)
{
    IAccessible *pacc = Accessible(hwnd);
    VARIANT var, varRole;

    if (pacc == NULL)
        return -1;

    var.vt = VT_I4;
    var.lVal = idChild;
    VariantInit(&varRole);
    IAccessible_get_accRole(pacc, var, &varRole);
    IAccessible_Release(pacc);
    return varRole.vt == VT_I4 ? varRole.lVal : -1;
}

static long StateOf(HWND hwnd, int idChild)
{
    IAccessible *pacc = Accessible(hwnd);
    VARIANT var, varState;

    if (pacc == NULL)
        return 0;

    var.vt = VT_I4;
    var.lVal = idChild;
    VariantInit(&varState);
    IAccessible_get_accState(pacc, var, &varState);
    IAccessible_Release(pacc);
    return varState.vt == VT_I4 ? varState.lVal : 0;
}

/* A name without its place, which is ", 3 of 20" at the end. */
static const WCHAR *Plain(const WCHAR *pszName)
{
    WCHAR *psz = NextBuffer();
    WCHAR *pszPlace;

    lstrcpynW(psz, pszName, TEXT_CCH);
    pszPlace = StrRChrW(psz, NULL, L',');
    if (pszPlace != NULL && StrStrW(pszPlace, L" of ") != NULL)
        *pszPlace = L'\0';
    return psz;
}

/* The line the keyboard is on, as the list box itself counts it; 1 is the first. */
static int FocusedLine(HWND hwndLB)
{
    return (int)SendMessageW(hwndLB, LB_GETCARETINDEX, 0, 0) + 1;
}

static const WCHAR *FocusedName(HWND hwndLB)
{
    const WCHAR *pszName = Plain(NameOf(hwndLB, FocusedLine(hwndLB)));

    if (s_fShow)
        printf("    \"%ls\"\n", pszName);
    return pszName;
}

/* The number of the line with this name, or 0. */
static int LineNamed(HWND hwndLB, const WCHAR *pszName)
{
    int cLines = (int)SendMessageW(hwndLB, LB_GETCOUNT, 0, 0);
    int i;

    for (i = 1; i <= cLines; i++)
    {
        if (lstrcmpW(Plain(NameOf(hwndLB, i)), pszName) == 0)
            return i;
    }
    return 0;
}

static void ShowAll(const char *pszWhat, HWND hwnd)
{
    int cLines = (int)SendMessageW(hwnd, LB_GETCOUNT, 0, 0);
    int i;

    if (!s_fShow)
        return;

    printf("  %s: \"%ls\" role %ld, %d lines\n", pszWhat, NameOf(hwnd, 0), RoleOf(hwnd, 0), cLines);
    for (i = 1; i <= cLines && i <= 40; i++)
        printf("    %d \"%ls\" role %ld state 0x%lX\n", i, NameOf(hwnd, i), RoleOf(hwnd, i), StateOf(hwnd, i));
}

/* ---- The tests ---- */

/* The first one: nothing has been pressed yet. Who opens a folder wants what is in it. */
static void the_keyboard_begins_in_the_list_of_files(void)
{
    HWND hwndFiles = FindList(IDC_FILELIST);

    CHECK(FocusWindow() == hwndFiles);
    CHECK(SendMessageW(hwndFiles, LB_GETSELCOUNT, 0, 0) == 1);
    CHECK_STR(FocusedName(hwndFiles), L"Alpha, folder");
}

static void every_line_of_the_file_list_has_a_name(void)
{
    HWND hwndFiles = FindList(IDC_FILELIST);
    int cLines, i;

    CHECK(hwndFiles != NULL);
    ShowAll("files", hwndFiles);
    CHECK_STR(NameOf(hwndFiles, 0), L"Files");

    cLines = (int)SendMessageW(hwndFiles, LB_GETCOUNT, 0, 0);
    CHECK(cLines == 5);
    for (i = 1; i <= cLines; i++)
        CHECK(NameOf(hwndFiles, i)[0] != L'\0');

    CHECK(LineNamed(hwndFiles, L"Up one folder") > 0);
    CHECK(LineNamed(hwndFiles, L"Alpha, folder") > 0);
    CHECK(LineNamed(hwndFiles, L"hello.txt") > 0);
    CHECK(RoleOf(hwndFiles, 1) == ROLE_SYSTEM_LISTITEM);
}

/* A screen reader does not count in a list it does not know, so the name does. */
static void every_line_says_how_many_there_are(void)
{
    HWND hwndFiles = FindList(IDC_FILELIST);
    HWND hwndTree = FindList(IDC_TREELIST);

    CHECK_STR(NameOf(hwndFiles, 1), L"Up one folder, 1 of 5");
    CHECK_STR(NameOf(hwndFiles, 5), L"second.txt, 5 of 5");

    /* In the tree they are counted among those in the same folder, open or not. */
    CHECK(StrStrW(NameOf(hwndTree, LineNamed(hwndTree, L"files")), L" of ") != NULL);
    CHECK(StrStrW(NameOf(hwndTree, 1), L" of ") == NULL);
}

static void with_details_the_size_is_told(void)
{
    HWND hwndFiles;
    int cLines, i, cFound = 0;

    Command(IDM_VDETAILS);
    hwndFiles = FindList(IDC_FILELIST);
    ShowAll("files with details", hwndFiles);

    cLines = (int)SendMessageW(hwndFiles, LB_GETCOUNT, 0, 0);
    for (i = 1; i <= cLines; i++)
    {
        if (StrCmpNW(NameOf(hwndFiles, i), L"hello.txt, 11 bytes, ", 21) == 0)
            cFound++;
    }
    CHECK(cFound == 1);

    Command(IDM_VNAME);
}

static void every_line_of_the_tree_has_a_name_and_is_a_tree_item(void)
{
    HWND hwndTree = FindList(IDC_TREELIST);
    int iLine;

    CHECK(hwndTree != NULL);
    ShowAll("tree", hwndTree);
    CHECK_STR(NameOf(hwndTree, 0), L"Folders");
    CHECK(RoleOf(hwndTree, 0) == ROLE_SYSTEM_OUTLINE);

    iLine = FocusedLine(hwndTree);
    CHECK_STR(FocusedName(hwndTree), L"files");
    CHECK(RoleOf(hwndTree, iLine) == ROLE_SYSTEM_OUTLINEITEM);
    CHECK((StateOf(hwndTree, iLine) & STATE_SYSTEM_SELECTED) != 0);
    CHECK((StateOf(hwndTree, 1) & STATE_SYSTEM_EXPANDED) != 0);
}

static void right_arrow_opens_a_folder_and_left_arrow_closes_it(void)
{
    HWND hwndTree = FindList(IDC_TREELIST);
    int iLine;

    SetFocus(hwndTree);
    PostMessageW(GetParent(hwndTree), WM_SETFOCUS, 0, 0);
    Settle();
    CHECK(FocusWindow() == hwndTree);

    iLine = FocusedLine(hwndTree);
    if (StateOf(hwndTree, iLine) & STATE_SYSTEM_EXPANDED)
        Key(VK_LEFT);
    CHECK(!(StateOf(hwndTree, iLine) & STATE_SYSTEM_EXPANDED));
    CHECK((StateOf(hwndTree, iLine) & STATE_SYSTEM_FOCUSED) != 0);

    Key(VK_RIGHT);
    CHECK((StateOf(hwndTree, iLine) & STATE_SYSTEM_EXPANDED) != 0);

    Key(VK_DOWN);
    CHECK_STR(FocusedName(hwndTree), L"Alpha");
}

/* Each of these events is something a screen reader speaks. */
static HWND s_hwndWatched;
static int  s_cFocusEvents, s_cStateEvents;
static LONG s_iToldLast;

/*
 * A list that gets the keyboard is told first, then its line. A screen reader
 * takes the two for one only when nothing comes between them, and when the
 * line is chosen already; or it says the line twice.
 */
static BOOL s_fListTold, s_fChosenLate, s_fComesBetween;

static void CALLBACK WatchProc(HWINEVENTHOOK hHook, DWORD dwEvent, HWND hwnd, LONG idObject, LONG idChild,
    DWORD idThread, DWORD dwTime)
{
    (void)hHook; (void)idThread;

    if (s_fListTold && s_cFocusEvents == 0 && hwnd != s_hwndWatched && idObject == OBJID_CLIENT)
        s_fComesBetween = TRUE;

    /* A longer tree gets a scroll bar, whose arrows tell of themselves. */
    if (hwnd != s_hwndWatched || idObject != OBJID_CLIENT)
        return;
    if (s_fShow)
        printf("    event 0x%lX line %ld at %lu\n", dwEvent, idChild, dwTime);
    /* The list itself comes first each time; what is spoken is the line. */
    if (dwEvent == EVENT_OBJECT_FOCUS && idChild != CHILDID_SELF)
    {
        s_cFocusEvents++;
        s_iToldLast = idChild;
    }
    if (dwEvent == EVENT_OBJECT_FOCUS && idChild == CHILDID_SELF)
        s_fListTold = TRUE;
    if (dwEvent >= EVENT_OBJECT_SELECTION && dwEvent <= EVENT_OBJECT_SELECTIONWITHIN && s_fListTold)
        s_fChosenLate = TRUE;
    if (dwEvent == EVENT_OBJECT_STATECHANGE)
        s_cStateEvents++;
}

static void Watch(void)
{
    s_cFocusEvents = s_cStateEvents = 0;
    s_fListTold = s_fChosenLate = s_fComesBetween = FALSE;
}

static void WaitWatched(void)
{
    DWORD dwStart;
    MSG msg;

    /* They come by way of the system, later on a slow machine; then a moment more, for one too many. */
    for (dwStart = GetTickCount(); GetTickCount() - dwStart < 2000; Sleep(20))
    {
        BOOL fTold = s_cFocusEvents != 0 || s_cStateEvents != 0;

        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
            DispatchMessageW(&msg);
        if (fTold)
            break;
    }
}

static void KeyWatched(UINT vkKey)
{
    Watch();
    Key(vkKey);
    WaitWatched();
}

static void opening_and_closing_a_folder_is_told_once(void)
{
    HWINEVENTHOOK hHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_STATECHANGE, NULL, WatchProc,
        s_pi.dwProcessId, 0, WINEVENT_OUTOFCONTEXT);

    CHECK(hHook != NULL);
    s_hwndWatched = FindList(IDC_TREELIST);

    /* Alpha, which holds Inner; the watching itself is proven by an arrow. */
    CHECK_STR(FocusedName(s_hwndWatched), L"Alpha");
    KeyWatched(VK_RIGHT);
    CHECK(s_cStateEvents == 1);
    CHECK(s_cFocusEvents == 0);
    KeyWatched(VK_LEFT);
    CHECK(s_cStateEvents == 1);
    CHECK(s_cFocusEvents == 0);
    KeyWatched(VK_DOWN);
    CHECK(s_cFocusEvents > 0);
    CHECK_STR(FocusedName(s_hwndWatched), L"Beta");
    KeyWatched(VK_UP);
    CHECK_STR(FocusedName(s_hwndWatched), L"Alpha");

    UnhookWinEvent(hHook);
}

/* Told of the line the keyboard is on, without a scan of the whole tree. */
static void a_closed_folder_says_that_it_can_be_opened(void)
{
    HWND hwndTree = FindList(IDC_TREELIST);

    CHECK_STR(FocusedName(hwndTree), L"Alpha");
    CHECK((StateOf(hwndTree, FocusedLine(hwndTree)) & STATE_SYSTEM_COLLAPSED) != 0);

    Key(VK_DOWN);
    CHECK_STR(FocusedName(hwndTree), L"Beta");
    CHECK((StateOf(hwndTree, FocusedLine(hwndTree)) & (STATE_SYSTEM_COLLAPSED | STATE_SYSTEM_EXPANDED)) == 0);

    Key(VK_UP);
    CHECK_STR(FocusedName(hwndTree), L"Alpha");
}

static void tab_goes_round_and_every_stop_has_a_name(void)
{
    HWND hwndTree = FindList(IDC_TREELIST);
    HWND ahwndStops[3];
    WCHAR szClass[64];
    int i;

    GoTo(hwndTree);
    for (i = 0; i < 3; i++)
    {
        ahwndStops[i] = FocusWindow();
        GetClassNameW(ahwndStops[i], szClass, 64);
        if (s_fShow)
            printf("    stop %d: %ls \"%ls\", line \"%ls\"\n", i + 1, szClass, NameOf(ahwndStops[i], 0),
                StrStrIW(szClass, L"ListBox") ? NameOf(ahwndStops[i], FocusedLine(ahwndStops[i])) : L"");
        CHECK(NameOf(ahwndStops[i], 0)[0] != L'\0');
        Key(VK_TAB);
    }

    /* With nothing chosen in the list of files, Enter did nothing. */
    CHECK(ahwndStops[1] == FindList(IDC_FILELIST));
    CHECK(SendMessageW(ahwndStops[1], LB_GETSELCOUNT, 0, 0) == 1);

    CHECK(ahwndStops[0] == hwndTree);
    CHECK(ahwndStops[1] != ahwndStops[0] && ahwndStops[2] != ahwndStops[1]);
    CHECK(FocusWindow() == hwndTree);
}

/* The line that was told last is the one the keyboard is on, and it alone is chosen. */
static BOOL IsToldAndChosen(HWND hwndLB)
{
    return s_iToldLast == FocusedLine(hwndLB) && SendMessageW(hwndLB, LB_GETSELCOUNT, 0, 0) == 1
        && SendMessageW(hwndLB, LB_GETSEL, (WPARAM)s_iToldLast - 1, 0) > 0;
}

static void TypeCapitalT(void)
{
    PostMessageW(FocusWindow(), WM_KEYDOWN, 'T', 1);
    PostMessageW(FocusWindow(), WM_KEYUP, 'T', 1 | ((LPARAM)3 << 30));
    Settle();
}

/* Not all the lines on the way as well: Delete would take them along. */
static void a_capital_letter_chooses_one_file_only(void)
{
    HWINEVENTHOOK hHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_NAMECHANGE, NULL, WatchProc,
        s_pi.dwProcessId, 0, WINEVENT_OUTOFCONTEXT);
    HWND hwndFiles = FindList(IDC_FILELIST);
    int cLines = (int)SendMessageW(hwndFiles, LB_GETCOUNT, 0, 0);

    s_hwndWatched = hwndFiles;
    GoTo(hwndFiles);
    KeyWatched(VK_HOME);
    CHECK(SendMessageW(hwndFiles, LB_GETCARETINDEX, 0, 0) == 0);
    Watch();
    WithShift(TypeCapitalT);
    WaitWatched();
    CHECK(s_cFocusEvents == 1);
    CHECK_STR(FocusedName(hwndFiles), L"third.txt");
    CHECK(SendMessageW(hwndFiles, LB_GETCARETINDEX, 0, 0) >= 2 && cLines >= 3);
    CHECK(SendMessageW(hwndFiles, LB_GETSELCOUNT, 0, 0) == 1);
    CHECK(SendMessageW(hwndFiles, LB_GETSEL, SendMessageW(hwndFiles, LB_GETCARETINDEX, 0, 0), 0) > 0);
    UnhookWinEvent(hHook);
    Key(VK_HOME);
    Key(VK_TAB);
    Key(VK_TAB);
}

/*
 * By Tab, by going into a folder, and by a letter; and each time it is told
 * once. The old line was told again when a folder opened, and by then it
 * had the name of a new one.
 */
static void the_line_come_to_in_the_list_of_files_is_told_and_chosen(void)
{
    HWINEVENTHOOK hHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_NAMECHANGE, NULL, WatchProc,
        s_pi.dwProcessId, 0, WINEVENT_OUTOFCONTEXT);
    HWND hwndTree = FindList(IDC_TREELIST);
    RECT rc;

    CHECK(hHook != NULL);
    s_hwndWatched = FindList(IDC_FILELIST);
    GoTo(hwndTree);
    SendMessageW(s_hwndWatched, LB_SETSEL, FALSE, -1);

    KeyWatched(VK_TAB);
    CHECK(FocusWindow() == s_hwndWatched);
    CHECK(s_cFocusEvents == 1);
    CHECK(s_fListTold && !s_fChosenLate && !s_fComesBetween);
    CHECK(IsToldAndChosen(s_hwndWatched));
    CHECK_STR(FocusedName(s_hwndWatched), L"Inner, folder");

    /* Into Inner, which is empty but for the way up, and back. */
    KeyWatched(VK_RETURN);
    CHECK(s_cFocusEvents == 1);
    CHECK_STR(FocusedName(s_hwndWatched), L"Up one folder");
    CHECK(IsToldAndChosen(s_hwndWatched));
    KeyWatched(VK_RETURN);
    CHECK(s_cFocusEvents == 1);
    CHECK_STR(FocusedName(s_hwndWatched), L"Inner, folder");
    CHECK(IsToldAndChosen(s_hwndWatched));

    KeyWatched('T');
    CHECK(s_cFocusEvents == 1);
    CHECK_STR(FocusedName(s_hwndWatched), L"third.txt");
    CHECK(IsToldAndChosen(s_hwndWatched));

    /* Another size of the window is no news of the line. */
    GetWindowRect(s_hwndFrame, &rc);
    Watch();
    SetWindowPos(s_hwndFrame, NULL, 0, 0, rc.right - rc.left - 40, rc.bottom - rc.top - 40,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    Settle();
    WaitWatched();
    CHECK(s_cFocusEvents == 0);
    SetWindowPos(s_hwndFrame, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    Settle();

    Key(VK_TAB);
    s_hwndWatched = hwndTree;
    KeyWatched(VK_TAB);
    CHECK(FocusWindow() == hwndTree);
    CHECK(s_cFocusEvents == 1);
    CHECK(s_fListTold && !s_fComesBetween);
    UnhookWinEvent(hHook);
}

/* It opened and closed the folder in the tree, which the arrow keys do already. */
static void enter_in_the_tree_goes_to_the_files_of_the_folder(void)
{
    HWINEVENTHOOK hHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_STATECHANGE, NULL, WatchProc,
        s_pi.dwProcessId, 0, WINEVENT_OUTOFCONTEXT);
    HWND hwndTree = FindList(IDC_TREELIST);
    int cLines;

    s_hwndWatched = FindList(IDC_FILELIST);
    GoTo(hwndTree);
    cLines = (int)SendMessageW(hwndTree, LB_GETCOUNT, 0, 0);

    KeyWatched(VK_RETURN);
    CHECK(FocusWindow() == s_hwndWatched);
    CHECK(s_cFocusEvents == 1);
    CHECK(IsToldAndChosen(s_hwndWatched));
    CHECK((int)SendMessageW(hwndTree, LB_GETCOUNT, 0, 0) == cLines);

    GoTo(hwndTree);
    UnhookWinEvent(hHook);
}

/* What the drive bar should say first of the drive with this letter. */
static void ExpectedDrive(WCHAR chDrive, WCHAR *pszOut)
{
    WCHAR szRoot[] = L"A:\\";
    WCHAR szLabel[MAX_PATH] = L"";

    szRoot[0] = chDrive;
    if (GetDriveTypeW(szRoot) == DRIVE_REMOTE || chDrive < L'C' ||
        !GetVolumeInformationW(szRoot, szLabel, MAX_PATH, NULL, NULL, NULL, NULL, 0))
        wnsprintfW(pszOut, TEXT_CCH, L"Drive %c", chDrive);
    else if (szLabel[0] == L'\0')
        wnsprintfW(pszOut, TEXT_CCH, L"Unlabeled drive %c", chDrive);
    else
        wnsprintfW(pszOut, TEXT_CCH, L"Drive %c, %s", chDrive, szLabel);
}

/* "Drive K, removable, 5 of 7" did not say which of the disks it is. */
/* Enter goes to the files; a double click still opens and closes the folder, and the keyboard stays in the tree. */
static void a_double_click_in_the_tree_opens_and_closes_the_folder(void)
{
    HWND hwndTree = FindList(IDC_TREELIST);
    int cLines, i;
    DWORD dwStart;
    RECT rc;

    GoTo(hwndTree);
    cLines = (int)SendMessageW(hwndTree, LB_GETCOUNT, 0, 0);
    for (i = 0; i < 2; i++)
    {
        SendMessageW(hwndTree, LB_GETITEMRECT, SendMessageW(hwndTree, LB_GETCURSEL, 0, 0), (LPARAM)&rc);
        /* At its top: the last line may be cut off by the edge of the window. */
        PostMessageW(hwndTree, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(rc.left + 60, rc.top + 2));
        PostMessageW(hwndTree, WM_LBUTTONUP, 0, MAKELPARAM(rc.left + 60, rc.top + 2));
        /* It opens when it has been read, and that takes as long as it takes. */
        dwStart = GetTickCount();
        while (((int)SendMessageW(hwndTree, LB_GETCOUNT, 0, 0) == cLines) != (i == 1) && GetTickCount() - dwStart < WAIT_MS)
            Sleep(50);
        Settle();
        if (s_fShow)
            printf("    %d lines, then %d\n", cLines, (int)SendMessageW(hwndTree, LB_GETCOUNT, 0, 0));
        CHECK(((int)SendMessageW(hwndTree, LB_GETCOUNT, 0, 0) == cLines) == (i == 1));
        CHECK(FocusWindow() == hwndTree);
    }
}

static void each_drive_says_its_label(void)
{
    WCHAR szLast[TEXT_CCH] = L"";
    WCHAR szExpected[TEXT_CCH];
    HWND hwndDrives;
    int cLabels = 0;

    GoTo(FindList(IDC_TREELIST));
    Key(VK_TAB);
    Key(VK_TAB);
    hwndDrives = FocusWindow();
    Sleep(1000);
    Key(VK_HOME);
    while (lstrcmpW(NameOf(hwndDrives, 0), szLast) != 0)
    {
        lstrcpynW(szLast, NameOf(hwndDrives, 0), TEXT_CCH);
        Key(VK_UP);
    }

    szLast[0] = L'\0';
    while (lstrcmpW(NameOf(hwndDrives, 0), szLast) != 0)
    {
        const WCHAR *psz;

        lstrcpynW(szLast, NameOf(hwndDrives, 0), TEXT_CCH);
        psz = StrStrIW(szLast, L"drive ");
        CHECK(psz != NULL);
        if (psz == NULL)
            break;
        ExpectedDrive(psz[6], szExpected);
        if (s_fShow)
            printf("    \"%ls\", expected \"%ls\"\n", szLast, szExpected);
        CHECK(StrCmpNW(szLast, szExpected, lstrlenW(szExpected)) == 0);
        cLabels += StrStrW(szExpected, L", ") != NULL || szExpected[0] == L'U';
        Key(VK_DOWN);
    }
    CHECK(cLabels > 0);
    GoTo(FindList(IDC_TREELIST));
}

/* It went to the tree of the new window, and the files were a Tab away. */
static void enter_on_a_drive_goes_to_its_files(void)
{
    HWND hwndFiles = FindList(IDC_FILELIST);
    HWND hwndNew;
    int i;

    GoTo(FindList(IDC_TREELIST));
    Key(VK_TAB);
    Key(VK_TAB);

    /* The last one may be a drive in the network that is not there. */
    for (i = 0; i < 26 && StrStrW(NameOf(FocusWindow(), 0), L", current") == NULL; i++)
        Key(VK_UP);
    Key(VK_RETURN);
    Sleep(500);
    Settle();
    hwndNew = FocusWindow();
    CHECK(hwndNew != hwndFiles);
    CHECK(GetDlgCtrlID(hwndNew) == IDC_FILELIST);
    CHECK(SendMessageW(hwndNew, LB_GETSELCOUNT, 0, 0) == 1);
    CHECK(FocusedName(hwndNew)[0] != L'\0');
    if (GetDlgCtrlID(hwndNew) != IDC_FILELIST)
        return;     /* closing that would close File Manager */

    /* The list, the window of the list, the window of the drive. */
    PostMessageW(GetParent(GetParent(hwndNew)), WM_CLOSE, 0, 0);
    Settle();
    CHECK(!IsWindow(hwndNew));
    GoTo(FindList(IDC_TREELIST));

    /* The window that was there before still has its names. */
    CHECK(NameOf(hwndFiles, 1)[0] != L'\0');
    CHECK(NameOf(FindList(IDC_TREELIST), 1)[0] != L'\0');
}

static void the_arrows_on_the_drive_bar_say_each_drive(void)
{
    WCHAR szBefore[TEXT_CCH];
    WCHAR szLast[TEXT_CCH] = L"";
    HWND hwndDrives;

    GoTo(FindList(IDC_TREELIST));
    Key(VK_TAB);
    Key(VK_TAB);
    hwndDrives = FocusWindow();
    lstrcpynW(szBefore, NameOf(hwndDrives, 0), TEXT_CCH);
    CHECK(StrStrIW(szBefore, L"drive ") != NULL);
    CHECK(StrStrW(szBefore, L"current") != NULL);
    CHECK(RoleOf(hwndDrives, 0) == ROLE_SYSTEM_PUSHBUTTON);

    if (GetLogicalDrives() & (GetLogicalDrives() - 1))
    {
        Key(VK_RIGHT);
        if (lstrcmpW(NameOf(hwndDrives, 0), szBefore) == 0)
            Key(VK_LEFT);
        if (s_fShow)
            printf("    \"%ls\" then \"%ls\"\n", szBefore, NameOf(hwndDrives, 0));
        CHECK(lstrcmpW(NameOf(hwndDrives, 0), szBefore) != 0);

        /* Up and Down as well, as in any list. */
        while (lstrcmpW(NameOf(hwndDrives, 0), szLast) != 0)
        {
            lstrcpynW(szLast, NameOf(hwndDrives, 0), TEXT_CCH);
            Key(VK_UP);
        }
        CHECK(StrStrW(szLast, L", 1 of ") != NULL);
        Key(VK_DOWN);
        CHECK(StrStrW(NameOf(hwndDrives, 0), L", 2 of ") != NULL);
    }
}

/* Three dots are no name: a screen reader says "button", or "dot dot dot". */
static BOOL CALLBACK CheckHasName(HWND hwnd, LPARAM lParam)
{
    WCHAR szClass[32] = L"", szText[256] = L"";
    int i;

    GetClassNameW(hwnd, szClass, ARRAYSIZE(szClass));
    if (lstrcmpiW(szClass, L"Button") != 0 || !(GetWindowLongW(hwnd, GWL_STYLE) & WS_VISIBLE))
        return TRUE;
    SendMessageW(hwnd, WM_GETTEXT, ARRAYSIZE(szText), (LPARAM)szText);
    if (s_fShow)
        printf("    \"%ls\"\n", szText);
    for (i = 0; szText[i] != L'\0' && !IsCharAlphaW(szText[i]); i++)
        ;
    CHECK(szText[i] != L'\0');
    (*(int *)lParam)++;
    return TRUE;
}

/* Chooses a command and returns the dialog that comes up. */
static HWND OpenDialog(UINT idCommand)
{
    DWORD dwStart = GetTickCount();
    HWND hwndDialog;

    PostMessageW(s_hwndFrame, WM_COMMAND, idCommand, 0);
    while ((hwndDialog = GetLastActivePopup(s_hwndFrame)) == s_hwndFrame && GetTickCount() - dwStart < WAIT_MS)
        Sleep(50);
    CHECK(hwndDialog != s_hwndFrame);
    Settle();
    return hwndDialog != s_hwndFrame ? hwndDialog : NULL;
}

static void CloseDialog(HWND hwndDialog, int idButton)
{
    PostMessageW(hwndDialog, WM_COMMAND, (WPARAM)idButton, 0);
    Settle();
    CHECK(GetLastActivePopup(s_hwndFrame) == s_hwndFrame);
}

static const WCHAR *TextOf(HWND hwnd)
{
    WCHAR *psz = NextBuffer();

    SendMessageW(hwnd, WM_GETTEXT, TEXT_CCH, (LPARAM)psz);
    if (s_fShow)
        printf("    \"%ls\"\n", psz);
    return psz;
}

static void every_button_of_the_preferences_has_a_name(void)
{
    HWND hwndDialog = OpenDialog(IDM_PREF);
    int cButtons = 0;

    if (hwndDialog == NULL)
        return;
    EnumChildWindows(hwndDialog, CheckHasName, (LPARAM)&cButtons);
    CHECK(cButtons >= 6);
    CloseDialog(hwndDialog, IDCANCEL);
}

static const WCHAR *Setting(const WCHAR *pszKey)
{
    WCHAR *psz = NextBuffer();

    WritePrivateProfileStringW(NULL, NULL, NULL, IniFile());
    GetPrivateProfileStringW(L"Settings", pszKey, L"(none)", psz, TEXT_CCH, IniFile());
    if (s_fShow)
        printf("    %ls=\"%ls\"\n", pszKey, psz);
    return psz;
}

/* Some screen readers count by themselves and then said "3 of 20" twice. F3 has the box to switch ours off. */
static void f3_can_leave_the_places_to_the_screen_reader(void)
{
    HWND hwndFiles = FindList(IDC_FILELIST), hwndTree = FindList(IDC_TREELIST), hwndDialog;
    int iLine = LineNamed(hwndTree, L"files"), i;

    for (i = 0; i < 2; i++)
    {
        Key(VK_F3);
        hwndDialog = GetLastActivePopup(s_hwndFrame);
        CHECK(hwndDialog != s_hwndFrame);
        if (hwndDialog == s_hwndFrame)
            return;
        CHECK(IsDlgButtonChecked(hwndDialog, IDC_PLACES) == (UINT)(i == 0));
        SendDlgItemMessageW(hwndDialog, IDC_PLACES, BM_CLICK, 0, 0);
        CloseDialog(hwndDialog, IDOK);
        CHECK_STR(Setting(L"TellPlaces"), i == 0 ? L"0" : L"1");
        CHECK((StrStrW(NameOf(hwndFiles, 1), L" of ") != NULL) == i);
        CHECK((StrStrW(NameOf(hwndTree, iLine), L" of ") != NULL) == i);
    }
}

/* ---- Go To ---- */

/* Waits until the text is there, which another thread may have to see to. */
static BOOL WaitForText(HWND hwnd, const WCHAR *pszPart)
{
    DWORD dwStart = GetTickCount();

    while (GetTickCount() - dwStart < WAIT_MS)
    {
        if (StrStrW(TextOf(hwnd), pszPart) != NULL)
            return TRUE;
        Sleep(100);
    }
    return FALSE;
}

/* The settings of a File Manager whose folders were never read must not lose the drives. */
static void saving_the_settings_keeps_the_drives_of_go_to(void)
{
    Command(IDM_SAVENOW);
    CHECK_STR(Setting(L"CachedPath"), s_szRoot);
    CHECK(Setting(L"GotoCachePunctuation")[0] != L'\0');
}

static void go_to_reads_the_folders_when_it_is_first_needed(void)
{
    HWND hwndDialog = OpenDialog(IDM_GOTODIR), hwndEdit, hwndLB, hwndStatus;

    if (hwndDialog == NULL)
        return;
    hwndEdit = GetDlgItem(hwndDialog, IDD_GOTODIR);
    hwndLB = GetDlgItem(hwndDialog, IDD_GOTOLIST);
    hwndStatus = GetDlgItem(hwndDialog, IDD_GOTOSTATUS);
    CHECK(FocusWindow() == hwndEdit);
    CHECK_STR(NameOf(hwndEdit, 0), L"Type part of a folder's name:");
    CHECK_STR(NameOf(hwndLB, 0), L"Folders found:");

    SendMessageW(hwndEdit, WM_SETTEXT, 0, (LPARAM)L"inn");
    CHECK(WaitForText(hwndStatus, L"\\files\\Alpha, 1 of 1"));
    CHECK(StrCmpNW(TextOf(hwndStatus), L"Inner, ", 7) == 0);     /* the name comes first */
    CHECK(SendMessageW(hwndLB, LB_GETCOUNT, 0, 0) == 1);

    SendMessageW(hwndEdit, WM_SETTEXT, 0, (LPARAM)L"qqqq");
    CHECK(WaitForText(hwndStatus, L"No folder found"));
    CloseDialog(hwndDialog, IDCANCEL);
}

static void the_drives_of_go_to_can_be_chosen(void)
{
    HWND hwndDialog = OpenDialog(IDM_PREF), hwndList;
    int cLines, iLast;
    RECT rc;

    if (hwndDialog == NULL)
        return;
    hwndList = GetDlgItem(hwndDialog, IDC_GOTODRIVES);
    CHECK_STR(NameOf(hwndList, 0), L"Goto Directory looks in these drives:");
    cLines = (int)SendMessageW(hwndList, LVM_GETITEMCOUNT, 0, 0);
    iLast = cLines - 1;
    CHECK(cLines >= 2);
    CHECK(StrStrW(NameOf(hwndList, 1), L":") == NameOf(hwndList, 1) + 1 || NameOf(hwndList, 1)[1] == L':');

    /* The folder of the test stands behind the drives, and it alone is checked. */
    CHECK_STR(NameOf(hwndList, cLines), s_szRoot);
    CHECK((SendMessageW(hwndList, LVM_GETITEMSTATE, 0, LVIS_STATEIMAGEMASK) >> 12) == 1);
    CHECK((SendMessageW(hwndList, LVM_GETITEMSTATE, (WPARAM)iLast, LVIS_STATEIMAGEMASK) >> 12) == 2);
    CloseDialog(hwndDialog, IDOK);
    CHECK_STR(Setting(L"CachedPath"), s_szRoot);

    hwndDialog = OpenDialog(IDM_PREF);
    if (hwndDialog == NULL)
        return;

    /* The arrow keys went to a check box that is there for Hebrew only, and is not seen. */
    SendMessageW(hwndDialog, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndDialog, IDC_GOTO), TRUE);
    Settle();
    CHECK(FocusWindow() == GetDlgItem(hwndDialog, IDC_GOTO));
    Key(VK_DOWN);
    GetClientRect(FocusWindow(), &rc);
    CHECK(!IsRectEmpty(&rc));

    /* Space takes the mark away. */
    hwndList = GetDlgItem(hwndDialog, IDC_GOTODRIVES);
    SendMessageW(hwndDialog, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
    Key(VK_END);
    Key(VK_SPACE);
    CHECK((SendMessageW(hwndList, LVM_GETITEMSTATE, (WPARAM)iLast, LVIS_STATEIMAGEMASK) >> 12) == 1);
    CloseDialog(hwndDialog, IDOK);
    CHECK_STR(Setting(L"CachedPath"), L"");

    hwndDialog = OpenDialog(IDM_GOTODIR);
    if (hwndDialog == NULL)
        return;
    CHECK(WaitForText(GetDlgItem(hwndDialog, IDD_GOTOSTATUS), L"No drive is chosen"));
    CloseDialog(hwndDialog, IDCANCEL);
}

static HWND FindBoxOf(DWORD idProcess);
static BOOL BeginsWith(const WCHAR *pszText, const WCHAR *pszStart);

/* ---- The address bar ---- */

/* The key with Alt. */
static void AltKey(UINT vkKey)
{
    HWND hwnd = FocusWindow();
    BOOL fAttached = AttachThreadInput(GetCurrentThreadId(), s_pi.dwThreadId, TRUE);
    BYTE abKeys[256];

    ZeroMemory(abKeys, sizeof(abKeys));
    SetKeyboardState(abKeys);
    PostMessageW(hwnd, WM_SYSKEYDOWN, vkKey, 1 | (1 << 29));
    Settle();
    if (fAttached)
        AttachThreadInput(GetCurrentThreadId(), s_pi.dwThreadId, FALSE);
}

/* Alt+D, and the box the keyboard is in then. */
static HWND GoToAddress(void)
{
    AltKey('D');
    CHECK(GetParent(FocusWindow()) == GetDlgItem(s_hwndFrame, IDC_ADDRESS));
    return FocusWindow();
}

static void TypeAddress(const WCHAR *pszPath)
{
    SendMessageW(GoToAddress(), WM_SETTEXT, 0, (LPARAM)pszPath);
    Key(VK_RETURN);
}

static BOOL WaitForFocusOn(const WCHAR *pszName)
{
    DWORD dwStart = GetTickCount();
    HWND hwndFiles;

    while (GetTickCount() - dwStart < WAIT_MS)
    {
        hwndFiles = FindList(IDC_FILELIST);
        if (FocusWindow() == hwndFiles && BeginsWith(FocusedName(hwndFiles), pszName))
            return TRUE;
        Sleep(100);
    }
    return FALSE;
}

static void alt_d_goes_to_an_address_bar_that_is_there_when_it_is_wanted(void)
{
    static WCHAR szLong[1000];
    HWND hwndCombo, hwndEdit, hwndBox = NULL;
    HWND hwndBefore;
    DWORD dwStart, dwFrom = 1, dwTo = 0;
    int i;

    GoTo(FindList(IDC_FILELIST));
    TypeAddress(InRoot(L"files"));
    CHECK(WaitForText(s_hwndFrame, L"\\files\\"));
    hwndBefore = FindList(IDC_FILELIST);
    CHECK(FocusWindow() == hwndBefore);
    hwndEdit = GoToAddress();
    hwndCombo = GetParent(hwndEdit);
    CHECK(IsWindowVisible(hwndCombo));
    CHECK_STR(NameOf(hwndCombo, 0), L"Address:");
    CHECK_STR(NameOf(hwndEdit, 0), L"Address:");
    CHECK_STR(TextOf(hwndEdit), InRoot(L"files"));
    SendMessageW(hwndEdit, EM_GETSEL, (WPARAM)&dwFrom, (LPARAM)&dwTo);
    CHECK(dwFrom == 0 && (int)dwTo == lstrlenW(InRoot(L"files")));

    /* The folder that was typed, and the drives after it. */
    CHECK(SendMessageW(hwndCombo, CB_GETCOUNT, 0, 0) >= 2);
    Key(VK_DOWN);
    CHECK(StrStrW(TextOf(hwndEdit), L":\\") != NULL);
    Key(VK_ESCAPE);
    CHECK(FocusWindow() == hwndBefore);
    CHECK(!IsWindowVisible(hwndCombo));

    TypeAddress(L"Alpha");
    CHECK(WaitForText(s_hwndFrame, L"\\files\\Alpha\\"));
    CHECK(FocusWindow() == FindList(IDC_FILELIST));
    CHECK(!IsWindowVisible(hwndCombo));

    /* A file is gone to in its folder. */
    TypeAddress(L"\"..\\second.txt\"");
    CHECK(WaitForFocusOn(L"second.txt"));
    CHECK(WaitForText(s_hwndFrame, L"\\files\\"));

    /* What is not there is told, and can be put right; so is what has no end once its names are put in. */
    for (i = 0; i < 100; i++)
        lstrcpyW(szLong + 9 * i, L"%PATHEXT%");
    for (i = 0; i < 2; i++)
    {
        const WCHAR *pszWrong = i == 0 ? L"not there" : szLong;

        SendMessageW(GoToAddress(), WM_SETTEXT, 0, (LPARAM)pszWrong);
        PostMessageW(hwndEdit, WM_KEYDOWN, VK_RETURN, 1);
        hwndBox = NULL;
        for (dwStart = GetTickCount(); hwndBox == NULL && GetTickCount() - dwStart < WAIT_MS; Sleep(50))
            hwndBox = FindBoxOf(s_pi.dwProcessId);
        CHECK(hwndBox != NULL);
        if (hwndBox != NULL)
            PostMessageW(hwndBox, WM_CLOSE, 0, 0);
        Settle();
        CHECK(FocusWindow() == hwndEdit);
        CHECK(StrCmpNW(TextOf(hwndEdit), pszWrong, 200) == 0);
        Key(VK_ESCAPE);
    }

    /* The last ones that were typed, the newest first. */
    GoToAddress();
    for (i = 0; i < 2; i++)
    {
        WCHAR *psz = NextBuffer();

        SendMessageW(hwndCombo, CB_GETLBTEXT, i, (LPARAM)psz);
        CHECK_STR(psz, InRoot(i == 0 ? L"files" : L"files\\Alpha"));
    }
    Key(VK_ESCAPE);
    CHECK(!IsWindowVisible(hwndCombo));

    /* Checked in the menu it stays, and tells the folder. */
    Command(IDM_ADDRESSBAR);
    CHECK_STR(Setting(L"AddressBar"), L"1");
    CHECK(IsWindowVisible(hwndCombo));
    TypeAddress(L"Alpha");
    CHECK(WaitForText(hwndEdit, L"\\files\\Alpha"));
    CHECK(IsWindowVisible(hwndCombo));
    TypeAddress(L"..");
    CHECK(WaitForText(s_hwndFrame, L"\\files\\"));
    CHECK_STR(TextOf(hwndEdit), InRoot(L"files"));
    Command(IDM_ADDRESSBAR);
    CHECK(!IsWindowVisible(hwndCombo));
    CHECK_STR(Setting(L"AddressBar"), L"0");

    /* Where the tests before this one left it. */
    TypeAddress(L"Alpha");
    CHECK(WaitForText(s_hwndFrame, L"\\files\\Alpha\\"));
}

/* ---- Split ---- */

static int WidthOfTree(void)
{
    RECT rc;

    GetWindowRect(FindList(IDC_TREELIST), &rc);
    return rc.right - rc.left;
}

/* Which of Name, All File Details and Partial Details is checked, as the menu is when it opens. */
static UINT WhichDetails(void)
{
    static const UINT c_auIds[] = { IDM_VNAME, IDM_VDETAILS, IDM_VOTHER };
    HMENU hMenu = GetMenu(s_hwndFrame), hView = NULL;
    UINT uFound = 0;
    int i;

    for (i = 0; i < GetMenuItemCount(hMenu); i++)
        if (GetMenuState(GetSubMenu(hMenu, i), IDM_VOTHER, MF_BYCOMMAND) != (UINT)-1)
        {
            hView = GetSubMenu(hMenu, i);
            SendMessageW(s_hwndFrame, WM_INITMENUPOPUP, (WPARAM)hView, i);
        }
    for (i = 0; i < (int)ARRAYSIZE(c_auIds); i++)
        if (GetMenuState(hView, c_auIds[i], MF_BYCOMMAND) & MF_CHECKED)
        {
            CHECK(uFound == 0);
            uFound = c_auIds[i];
        }
    return uFound;
}

/* A box of Partial Details, as Space does it. */
static void Click(HWND hwndDialog, int idBox)
{
    SendMessageW(GetDlgItem(hwndDialog, idBox), BM_CLICK, 0, 0);
}

/* Up to 0.5.3 nothing could be chosen with only the tree, and Partial Details stayed checked. */
static void partial_details_can_be_left_again(void)
{
    UINT uBefore = WhichDetails();
    HWND hwndDialog;

    Command(IDM_VDETAILS);
    hwndDialog = OpenDialog(IDM_VOTHER);
    Click(hwndDialog, IDD_TIME);
    CloseDialog(hwndDialog, IDOK);
    CHECK(WhichDetails() == IDM_VOTHER);

    hwndDialog = OpenDialog(IDM_VOTHER);
    CHECK(!IsDlgButtonChecked(hwndDialog, IDD_TIME));
    CHECK_STR(NameOf(GetDlgItem(hwndDialog, IDD_ALLDETAILS), 0), L"All Details");
    CloseDialog(hwndDialog, IDD_ALLDETAILS);
    CHECK(WhichDetails() == IDM_VDETAILS);

    Command(IDM_TREEONLY);
    hwndDialog = OpenDialog(IDM_VOTHER);
    Click(hwndDialog, IDD_TIME);
    CloseDialog(hwndDialog, IDOK);
    CHECK(WhichDetails() == IDM_VOTHER);
    CHECK(!(GetMenuState(GetMenu(s_hwndFrame), IDM_VDETAILS, MF_BYCOMMAND) & MF_GRAYED));
    Command(IDM_VDETAILS);
    CHECK(WhichDetails() == IDM_VDETAILS);
    Command(IDM_BOTH);
    CHECK(WhichDetails() == IDM_VDETAILS);
    CHECK(FindList(IDC_FILELIST) != NULL);
    Command(uBefore);
}

static void split_is_a_slider_and_the_window_follows(void)
{
    int cxBefore = WidthOfTree(), cxWider;
    HWND hwndDialog = OpenDialog(IDM_SPLIT), hwndBar;

    if (hwndDialog == NULL)
        return;
    hwndBar = GetDlgItem(hwndDialog, IDC_SPLITBAR);
    CHECK(FocusWindow() == hwndBar);
    CHECK_STR(NameOf(hwndBar, 0), L"Width of the folder tree, in percent:");
    CHECK(SendMessageW(hwndBar, TBM_GETPOS, 0, 0) > 5);
    Key(VK_RIGHT);
    Key(VK_RIGHT);
    CHECK(WidthOfTree() > cxBefore);
    CloseDialog(hwndDialog, IDCANCEL);
    CHECK(WidthOfTree() == cxBefore);

    hwndDialog = OpenDialog(IDM_SPLIT);
    if (hwndDialog == NULL)
        return;
    Key(VK_RIGHT);
    Key(VK_RIGHT);
    cxWider = WidthOfTree();
    CloseDialog(hwndDialog, IDOK);
    CHECK(cxWider > cxBefore && WidthOfTree() == cxWider);

    /* At the end there is only the tree, and at the beginning only the files. */
    hwndDialog = OpenDialog(IDM_SPLIT);
    if (hwndDialog == NULL)
        return;
    Key(VK_HOME);
    CHECK(FindList(IDC_TREELIST) != NULL);
    CloseDialog(hwndDialog, IDOK);
    CHECK(FindList(IDC_TREELIST) == NULL);
    CHECK(FindList(IDC_FILELIST) != NULL);
    Command(IDM_BOTH);
    CHECK(FindList(IDC_TREELIST) != NULL);
}

/* ---- Help ---- */

static void CheckKeys(HWND hwndDialog)
{
    WCHAR *pszAll = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8192 * sizeof(WCHAR));

    CHECK_STR(TextOf(hwndDialog), L"Keyboard Shortcuts");
    SendMessageW(FindWindowExW(hwndDialog, NULL, L"Edit", NULL), WM_GETTEXT, 8192, (LPARAM)pszAll);
    if (s_fShow)
        printf("%ls\n", pszAll);
    CHECK(StrStrW(pszAll, L"Ctrl+I: Sort by Size\r\n") != NULL);
    CHECK(StrStrW(pszAll, L"Ctrl+G: Goto Directory\r\n") != NULL);
    CHECK(StrStrW(pszAll, L"Shift+F1: Keyboard Shortcuts\r\n") != NULL);
    CHECK(StrStrW(pszAll, L"Backspace or Alt+Left Arrow") != NULL);
    HeapFree(GetProcessHeap(), 0, pszAll);
    CloseDialog(hwndDialog, IDCANCEL);
}

/* No help file lies beside the program of the tests; then F1 shows the keys as well. */
static void all_keys_are_listed_and_help_never_fails(void)
{
    HWND hwndDialog = OpenDialog(IDM_HELPKEYS);
    WCHAR szBook[MAX_PATH];

    if (hwndDialog != NULL)
        CheckKeys(hwndDialog);

    lstrcpynW(szBook, s_szExe, MAX_PATH);
    PathRemoveFileSpecW(szBook);
    PathAppendW(szBook, L"winfile.chm");
    if (PathFileExistsW(szBook))
        return;
    hwndDialog = OpenDialog(IDM_HELPINDEX);
    if (hwndDialog != NULL)
        CheckKeys(hwndDialog);
}

static void the_network_drive_dialog_is_in_the_disk_menu(void)
{
    WCHAR szText[128] = L"";
    HMENU hMenu = GetMenu(s_hwndFrame);
    DWORD dwStart = GetTickCount();

    /* It is added once the network has been looked at, a little after the start. */
    while (GetMenuState(hMenu, IDM_CONNECT, MF_BYCOMMAND) == (UINT)-1 && GetTickCount() - dwStart < WAIT_MS)
        Sleep(100);

    GetMenuStringW(hMenu, IDM_CONNECT, szText, 128, MF_BYCOMMAND);
    if (s_fShow)
        printf("    \"%ls\"\n", szText);
    CHECK_STR(szText, L"Connect &Network Drive...");
    CHECK(GetMenuState(hMenu, IDM_DISCONNECT, MF_BYCOMMAND) != (UINT)-1);
}

/* Windows XP keeps the window of a menu that was closed, but does not show it. */
static HWND FindOpenMenu(HWND hwndAfter)
{
    HWND hwnd = hwndAfter;

    while ((hwnd = FindWindowExW(NULL, hwnd, L"#32768", NULL)) != NULL && !IsWindowVisible(hwnd))
        ;
    return hwnd;
}

static HWND FindMenu(HWND hwndAfter)
{
    DWORD dwStart = GetTickCount();
    HWND hwnd;

    while ((hwnd = FindOpenMenu(hwndAfter)) == NULL && GetTickCount() - dwStart < WAIT_MS)
        Sleep(50);
    return hwnd;
}

static HMENU MenuOf(HWND hwnd)
{
    return hwnd ? (HMENU)SendMessageW(hwnd, 0x01E1 /* MN_GETHMENU */, 0, 0) : NULL;
}

static const WCHAR *MenuText(HMENU hMenu, UINT uItem, UINT uFlags)
{
    WCHAR *psz = NextBuffer();

    GetMenuStringW(hMenu, uItem, psz, TEXT_CCH, uFlags);
    return psz;
}

/* The Applications key on a line of the file list; returns the menu that came up. */
static HWND OpenMenuOn(int iLine)
{
    HWND hwndFiles = FindList(IDC_FILELIST);
    int i;

    for (i = 0; i < 4 && FocusWindow() != hwndFiles; i++)
        Key(VK_TAB);
    CHECK(FocusWindow() == hwndFiles);

    SendMessageW(hwndFiles, LB_SETSEL, FALSE, -1);
    SendMessageW(hwndFiles, LB_SETSEL, TRUE, iLine);
    SendMessageW(hwndFiles, LB_SETCARETINDEX, (WPARAM)iLine, 0);
    PostMessageW(GetParent(hwndFiles), WM_CONTEXTMENU, (WPARAM)hwndFiles, -1);
    return FindMenu(NULL);
}

static void CloseMenus(void)
{
    HWND hwnd;
    int i;

    for (i = 0; i < 6 && (hwnd = FindOpenMenu(NULL)) != NULL; i++)
    {
        PostMessageW(hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
        Sleep(150);
    }
    Settle();
    CHECK(FindOpenMenu(NULL) == NULL);
}

static void the_menu_of_a_file_has_open_with_and_all_that_windows_offers(void)
{
    HWND hwndFiles = FindList(IDC_FILELIST);
    int cLines = (int)SendMessageW(hwndFiles, LB_GETCOUNT, 0, 0);
    BOOL fLineBefore = TRUE, fNamed = TRUE;
    int cWindows = 0, cSubmenus = 0, cDeletes = 0, cOpenWith = 0, cNotepads = 0;
    HMENU hMenu, hPrograms = NULL;
    HWND hwndMenu;
    int cItems, i;

    CHECK_STR(MenuText(GetMenu(s_hwndFrame), IDM_OPENWITH, MF_BYCOMMAND), L"Open &With");

    /* The last line is a file, the first a folder, which no program can be chosen for. */
    CHECK_STR(Plain(NameOf(hwndFiles, cLines)), L"third.txt");
    hMenu = MenuOf(OpenMenuOn(0));
    CHECK((GetMenuState(hMenu, IDM_OPENWITH, MF_BYCOMMAND) & MF_GRAYED) != 0);
    CloseMenus();

    hwndMenu = OpenMenuOn(cLines - 1);
    hMenu = MenuOf(hwndMenu);
    CHECK_STR(MenuText(hMenu, IDM_OPENWITH, MF_BYCOMMAND), L"Open Wit&h");
    CHECK((GetMenuState(hMenu, IDM_OPENWITH, MF_BYCOMMAND) & MF_GRAYED) == 0);
    cItems = GetMenuItemCount(hMenu);

    /*
     * What Windows and the programs have for it is in the same menu, with
     * their submenus: 7-Zip is one key away. Every entry has a name, and
     * no line follows another. What File Manager has itself is there once.
     */
    for (i = 0; i < cItems; i++)
    {
        const WCHAR *pszText = MenuText(hMenu, (UINT)i, MF_BYPOSITION);
        MENUITEMINFOW mii;
        BOOL fLine;

        ZeroMemory(&mii, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE;
        GetMenuItemInfoW(hMenu, (UINT)i, TRUE, &mii);
        fLine = (mii.fType & MFT_SEPARATOR) != 0;

        if (s_fShow)
            printf("    %s \"%ls\"\n", fLine ? "line" : "entry", pszText);
        if (fLine ? fLineBefore : pszText[0] == L'\0' || pszText[0] == L'{')
            fNamed = FALSE;
        fLineBefore = fLine;
        cWindows += GetMenuItemID(hMenu, i) != (UINT)-1 && GetMenuItemID(hMenu, i) >= 0x5000;
        cSubmenus += GetSubMenu(hMenu, i) != NULL;
        cOpenWith += StrCmpNIW(pszText, L"Open Wit", 8) == 0;
        if (GetSubMenu(hMenu, i) != NULL && StrCmpNIW(pszText, L"Open Wit", 8) == 0)
            hPrograms = GetSubMenu(hMenu, i);
        cDeletes += StrCmpNIW(pszText, L"&Delete", 7) == 0;
    }
    CHECK(fNamed);
    CHECK(cWindows > 0);
    CHECK(cSubmenus > 0);
    CHECK(cDeletes == 1);

    /* One "Open With", and in it the programs by name, with Notepad for a text, before the window with all. */
    CHECK(cOpenWith == 1);
    SendMessageW(FindWindowW(L"WFS_MenuOwner", NULL), WM_INITMENUPOPUP, (WPARAM)hPrograms, 0);
    cItems = GetMenuItemCount(hPrograms);
    CHECK(cItems >= 3);
    for (i = 0; i < cItems - 2; i++)
    {
        const WCHAR *pszText = MenuText(hPrograms, (UINT)i, MF_BYPOSITION);

        if (s_fShow)
            printf("    program \"%ls\"\n", pszText);
        CHECK(pszText[0] != L'\0');
        cNotepads += StrStrIW(pszText, L"Notepad") != NULL;
    }
    CHECK(cNotepads == 1);
    CHECK_STR(MenuText(hPrograms, (UINT)(cItems - 1), MF_BYPOSITION), L"&Choose an App...");
    CloseMenus();
}

static int s_cFolderWindows;

static BOOL CALLBACK CountFolderWindow(HWND hwnd, LPARAM lParam)
{
    WCHAR szTitle[TEXT_CCH];

    GetWindowTextW(hwnd, szTitle, TEXT_CCH);
    s_cFolderWindows += GetParent(hwnd) == (HWND)lParam && StrStrIW(szTitle, L"\\marks\\") != NULL;
    return TRUE;
}

/* Asks the window to close, if one is given, until that many are left. */
static BOOL WaitForFolderWindows(HWND hwndMDI, HWND hwndClose, int cWanted)
{
    DWORD dwStart = GetTickCount();

    do
    {
        if (hwndClose != NULL)
            PostMessageW(hwndClose, WM_SYSCOMMAND, SC_CLOSE, 0);
        Settle();
        s_cFolderWindows = 0;
        EnumChildWindows(hwndMDI, CountFolderWindow, (LPARAM)hwndMDI);
    } while (s_cFolderWindows != cWanted && GetTickCount() - dwStart < WAIT_MS);
    return s_cFolderWindows == cWanted;
}

/* The first and the third of three, folders all: a test starts no other programs. */
/* By the box on F3, which must show that it is the other way round so far. */
static void SwitchSeveralFiles(BOOL fOn)
{
    HWND hwndDialog;

    Key(VK_F3);
    hwndDialog = GetLastActivePopup(s_hwndFrame);
    CHECK(hwndDialog != s_hwndFrame && IsDlgButtonChecked(hwndDialog, IDC_SEVERAL) == (UINT)!fOn);
    if (hwndDialog == s_hwndFrame)
        return;
    SendDlgItemMessageW(hwndDialog, IDC_SEVERAL, BM_CLICK, 0, 0);
    CloseDialog(hwndDialog, IDOK);
    CHECK_STR(Setting(L"SeveralFiles"), fOn ? L"1" : L"0");
}

static void ctrl_space_marks_and_enter_opens_all(void)
{
    HWND hwndFiles, hwndMDI, hwnd;
    int i;

    CreateDirectoryW(InRoot(L"marks"), NULL);
    CreateDirectoryW(InRoot(L"marks\\a"), NULL);
    CreateDirectoryW(InRoot(L"marks\\b"), NULL);
    CreateDirectoryW(InRoot(L"marks\\c"), NULL);
    TypeAddress(InRoot(L"marks"));
    CHECK(WaitForFocusOn(L"a, folder"));
    hwndFiles = FindList(IDC_FILELIST);
    GoTo(hwndFiles);

    /* Not before it is asked for. */
    Key(VK_HOME);
    CtrlKey(VK_DOWN);
    CHECK(SendMessageW(hwndFiles, LB_GETSEL, 0, 0) == 0);
    SwitchSeveralFiles(TRUE);

    Key(VK_HOME);
    Key(VK_DOWN);
    CtrlKey(VK_DOWN);
    CHECK(SendMessageW(hwndFiles, LB_GETCARETINDEX, 0, 0) == 2);
    CHECK(SendMessageW(hwndFiles, LB_GETSEL, 1, 0) > 0);
    CHECK(SendMessageW(hwndFiles, LB_GETSEL, 2, 0) == 0);
    CtrlKey(VK_DOWN);
    CtrlKey(VK_SPACE);
    CHECK(SendMessageW(hwndFiles, LB_GETSEL, 3, 0) > 0);
    CtrlKey(VK_SPACE);
    CHECK(SendMessageW(hwndFiles, LB_GETSEL, 3, 0) == 0);
    CtrlKey(VK_SPACE);
    CHECK(SendMessageW(hwndFiles, LB_GETSELCOUNT, 0, 0) == 2);

    hwndMDI = FindWindowExW(s_hwndFrame, NULL, L"MDICLIENT", NULL);
    Key(VK_RETURN);
    CHECK(WaitForFolderWindows(hwndMDI, NULL, 3));    /* this one, a and c */

    /* Closed as by hand: a window that still reads its folders does not go, and one that is made to go then crashes. */
    for (i = 2; i > 0; i--)
    {
        hwnd = (HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0);
        CHECK(WaitForFolderWindows(hwndMDI, hwnd, i));
    }

    /* Windows XP keeps the settings for the next run too. */
    SwitchSeveralFiles(FALSE);
}

/* Shift+F8 is such a command; the test presses no Shift. */
static void one_by_one_it_is_said_first_what_is_chosen(void)
{
    HWND hwndFiles;

    CreateDirectoryW(InRoot(L"ones"), NULL);
    CreateDirectoryW(InRoot(L"ones\\a"), NULL);
    CreateDirectoryW(InRoot(L"ones\\b"), NULL);
    CreateDirectoryW(InRoot(L"ones\\c"), NULL);
    TypeAddress(InRoot(L"ones"));
    CHECK(WaitForFocusOn(L"a, folder"));
    hwndFiles = FindList(IDC_FILELIST);
    GoTo(hwndFiles);

    Key(VK_HOME);
    Key(VK_DOWN);
    Command(IDM_MARKMODE);
    CHECK(StrCmpNW(NameOf(hwndFiles, 2), L"Selecting one by one with Space, selected, a, folder", 52) == 0);

    Key(VK_DOWN);
    Key(VK_DOWN);
    CHECK(StrCmpNW(NameOf(hwndFiles, 3), L"not selected, b, folder", 23) == 0);
    Key(VK_SPACE);
    CHECK(StrCmpNW(NameOf(hwndFiles, 4), L"selected, c, folder", 19) == 0);
    CHECK(SendMessageW(hwndFiles, LB_GETSELCOUNT, 0, 0) == 2);

    /* With Escape the files stay chosen, and the arrows choose again. */
    Key(VK_ESCAPE);
    CHECK(SendMessageW(hwndFiles, LB_GETSELCOUNT, 0, 0) == 2);
    Key(VK_UP);
    CHECK(SendMessageW(hwndFiles, LB_GETSELCOUNT, 0, 0) == 1);
    CHECK(StrCmpNW(NameOf(hwndFiles, 3), L"b, folder", 9) == 0);
}

/* As in Explorer: Backspace goes back to before a jump, and Alt+Up Arrow to what is above, however one came there. */
static void back_is_where_one_was_and_up_is_above(void)
{
    HWND hwndMDI = FindWindowExW(s_hwndFrame, NULL, L"MDICLIENT", NULL);
    HWND hwndFirst, hwndSecond;

    CreateDirectoryW(InRoot(L"here"), NULL);
    CreateDirectoryW(InRoot(L"here\\in"), NULL);
    CreateDirectoryW(InRoot(L"there"), NULL);
    CreateDirectoryW(InRoot(L"there\\deep"), NULL);
    TypeAddress(InRoot(L"here"));
    CHECK(WaitForFocusOn(L"in, folder"));
    hwndFirst = (HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0);

    TypeAddress(InRoot(L"there\\deep"));
    CHECK(StrStrIW(TextOf(hwndFirst), L"\\there\\deep\\") != NULL);
    Key(VK_BACK);
    CHECK(StrStrIW(TextOf(hwndFirst), L"\\here\\*") != NULL);
    SendMessageW(s_hwndFrame, WM_COMMAND, IDM_HISTORYFWD, 0);
    Settle();
    CHECK(StrStrIW(TextOf(hwndFirst), L"\\there\\deep\\") != NULL);

    AltKey(VK_UP);
    CHECK(StrStrIW(TextOf(hwndFirst), L"\\there\\*") != NULL);
    CHECK(WaitForFocusOn(L"deep, folder"));
    Key(VK_BACK);
    CHECK(StrStrIW(TextOf(hwndFirst), L"\\there\\deep\\") != NULL);

    /* A second window does not lead back into the first. */
    SendMessageW(s_hwndFrame, WM_COMMAND, IDM_NEWWINDOW, 0);
    Settle();
    hwndSecond = (HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0);
    CHECK(hwndSecond != hwndFirst);
    TypeAddress(InRoot(L"here\\in"));
    SendMessageW(hwndMDI, WM_MDIACTIVATE, (WPARAM)hwndFirst, 0);
    Settle();
    Key(VK_BACK);
    CHECK(StrStrIW(TextOf(hwndFirst), L"\\here\\*") != NULL);
    CHECK(StrStrIW(TextOf(hwndSecond), L"\\here\\in\\") != NULL);
    PostMessageW(hwndSecond, WM_SYSCOMMAND, SC_CLOSE, 0);
    Settle();
}

static void two_folders_side_by_side_copy_into_each_other(void)
{
    HWND hwndMDI = FindWindowExW(s_hwndFrame, NULL, L"MDICLIENT", NULL);
    HWND hwndLeft, hwndRight, hwndDialog, hwndPane;
    WCHAR szTo[MAX_PATH], szTitle[600];
    RECT rcBefore, rcLeft, rcRight;
    int i, cRight;
    DWORD dwStart;
    BOOL fBeside;

    CreateDirectoryW(InRoot(L"pair"), NULL);
    CreateDirectoryW(InRoot(L"pair\\a"), NULL);
    CreateDirectoryW(InRoot(L"pair\\b"), NULL);
    TypeAddress(InRoot(L"pair"));
    CHECK(WaitForFocusOn(L"a, folder"));
    hwndLeft = (HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0);

    /* Ctrl+2 opens the same folder beside this one, and a second time leaves all as it was. So does Ctrl+1. */
    GetWindowRect(hwndLeft, &rcBefore);
    for (i = 0; i < 2; i++)
    {
        CtrlKey('2');
        hwndRight = (HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0);
        CHECK(hwndRight != hwndLeft);
        CtrlKey(i == 0 ? '2' : '1');
        CHECK((HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0) == hwndLeft);
        CHECK(GetWindowRect(hwndLeft, &rcLeft) && EqualRect(&rcLeft, &rcBefore));
        CHECK(WaitForFocusOn(L"a, folder"));
        for (dwStart = GetTickCount(); IsWindow(hwndRight) && GetTickCount() - dwStart < WAIT_MS;)
            Settle();
        CHECK(!IsWindow(hwndRight));
        GetWindowTextW(hwndLeft, szTitle, ARRAYSIZE(szTitle));
        CHECK(StrStrW(szTitle, L"*.*:") == NULL);
    }

    /* Twice so fast that the second window is still being made. */
    for (i = 0; i < 5; i++)
    {
        PostMessageW(s_hwndFrame, WM_COMMAND, IDM_PAIR, 0);
        PostMessageW(s_hwndFrame, WM_COMMAND, IDM_PAIR, 0);
        Settle();
        dwStart = GetTickCount();
        do
        {
            Settle();
            hwndRight = GetWindow(hwndLeft, GW_HWNDNEXT);
        } while (hwndRight != NULL && GetTickCount() - dwStart < WAIT_MS);
        CHECK(hwndRight == NULL && GetWindow(hwndLeft, GW_HWNDPREV) == NULL);
        CHECK((HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0) == hwndLeft);
        CHECK(GetWindowRect(hwndLeft, &rcLeft) && EqualRect(&rcLeft, &rcBefore));
    }

    CtrlKey('2');
    hwndRight = (HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0);
    CHECK(hwndRight != hwndLeft);
    /* On a busy computer the window is still being laid out for a moment. */
    dwStart = GetTickCount();
    do
    {
        Settle();
        GetWindowRect(hwndLeft, &rcLeft);
        GetWindowRect(hwndRight, &rcRight);
        fBeside = rcLeft.right == rcRight.left && rcLeft.top == rcRight.top && rcLeft.bottom == rcRight.bottom;
    } while (!fBeside && GetTickCount() - dwStart < WAIT_MS);
    if (s_fShow || !fBeside)
        printf("    %ld,%ld to %ld,%ld and %ld,%ld to %ld,%ld\n", rcLeft.left, rcLeft.top, rcLeft.right, rcLeft.bottom,
            rcRight.left, rcRight.top, rcRight.right, rcRight.bottom);
    CHECK(fBeside);
    CHECK(WaitForFocusOn(L"a, folder"));
    TypeAddress(InRoot(L"pair\\a"));
    Settle();
    SendMessageW(hwndMDI, WM_MDIACTIVATE, (WPARAM)hwndLeft, 0);
    CHECK((HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0) == hwndLeft);

    /* F6 goes round the panes of both and is caught in neither: the tree and the files of one, then of the other. */
    hwndPane = FocusWindow();
    for (i = cRight = 0; i < 8; i++)
    {
        Key(VK_F6);
        cRight += IsChild(hwndRight, FocusWindow());
        if (FocusWindow() == hwndPane)
            break;
    }
    if (s_fShow)
        printf("    back after %d, %d on the right\n", i + 1, cRight);
    CHECK(i + 1 == 4 && cRight == 2);
    CHECK((HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0) == hwndLeft);

    /* F4 is the address bar, as in Explorer, and Escape leads back. */
    Key(VK_F4);
    GetClassNameW(FocusWindow(), szTo, MAX_PATH);
    CHECK(lstrcmpiW(szTo, L"Edit") == 0);
    Key(VK_ESCAPE);
    CHECK(FocusWindow() == hwndPane);

    Key(VK_F8);
    hwndDialog = GetLastActivePopup(s_hwndFrame);
    CHECK(hwndDialog != s_hwndFrame);
    SendDlgItemMessageW(hwndDialog, IDD_TO, WM_GETTEXT, MAX_PATH, (LPARAM)szTo);
    if (s_fShow)
        printf("    to \"%ls\"\n", szTo);
    CHECK(StrStrIW(szTo, L"\\pair\\a") != NULL);
    CloseDialog(hwndDialog, IDCANCEL);

    SendMessageW(hwndMDI, WM_MDIACTIVATE, (WPARAM)hwndRight, 0);
    /* A window that still reads its folders does not go yet. */
    dwStart = GetTickCount();
    while (IsWindow(hwndRight) && GetTickCount() - dwStart < WAIT_MS)
    {
        PostMessageW(hwndRight, WM_SYSCOMMAND, SC_CLOSE, 0);
        Settle();
    }
    CHECK(!IsWindow(hwndRight));

    /* A second window that was there before stays, and goes back to its place. */
    SendMessageW(hwndMDI, WM_MDIACTIVATE, (WPARAM)hwndLeft, 0);
    SendMessageW(s_hwndFrame, WM_COMMAND, IDM_NEWWINDOW, 0);
    Settle();
    hwndRight = (HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0);
    CHECK(hwndRight != hwndLeft);
    SendMessageW(s_hwndFrame, WM_COMMAND, IDM_CASCADE, 0);
    Settle();
    GetWindowRect(hwndRight, &rcRight);
    CtrlKey('2');
    CHECK(GetWindowRect(hwndRight, &rcBefore) && !EqualRect(&rcBefore, &rcRight));
    CtrlKey('2');
    Settle();
    CHECK(IsWindow(hwndRight) && GetWindowRect(hwndRight, &rcBefore) && EqualRect(&rcBefore, &rcRight));

    /* The one the user is in may fill the whole window; then it does so again. */
    SendMessageW(hwndMDI, WM_MDIMAXIMIZE, (WPARAM)hwndLeft, 0);
    Settle();
    GetWindowRect(hwndLeft, &rcBefore);
    CtrlKey('2');
    CHECK(!IsZoomed(hwndLeft) && !IsZoomed(hwndRight));
    CtrlKey('2');
    Settle();
    GetWindowRect(hwndLeft, &rcLeft);
    CHECK(IsZoomed(hwndLeft) && EqualRect(&rcLeft, &rcBefore));
    SendMessageW(hwndMDI, WM_MDIRESTORE, (WPARAM)hwndLeft, 0);

    /* Or the same folder twice, whatever else is open, if that is chosen on the settings. */
    for (i = 1; i >= 0; i--)
    {
        hwndDialog = OpenDialog(IDM_PREF);
        SendDlgItemMessageW(hwndDialog, IDC_PAIRCHOICE, CB_SETCURSEL, (WPARAM)i, 0);
        CloseDialog(hwndDialog, IDOK);
        SendMessageW(hwndMDI, WM_MDIACTIVATE, (WPARAM)hwndLeft, 0);
        CtrlKey('2');
        CHECK(((HWND)SendMessageW(hwndMDI, WM_MDIGETACTIVE, 0, 0) == hwndRight) == (i == 0));
        CtrlKey('2');
        Settle();
        CHECK(IsWindow(hwndRight));
    }
    SendMessageW(hwndMDI, WM_MDIACTIVATE, (WPARAM)hwndRight, 0);
    dwStart = GetTickCount();
    while (IsWindow(hwndRight) && GetTickCount() - dwStart < WAIT_MS)
    {
        PostMessageW(hwndRight, WM_SYSCOMMAND, SC_CLOSE, 0);
        Settle();
    }
    CHECK(!IsWindow(hwndRight));
}

/* A file that was last written on the first of January of that year. */
static void MakeOldFile(const WCHAR *pszRelative, WORD wYear)
{
    SYSTEMTIME st;
    FILETIME ft;
    HANDLE hFile;

    MakeFile(pszRelative, "old");
    ZeroMemory(&st, sizeof(st));
    st.wYear = wYear;
    st.wMonth = st.wDay = 1;
    st.wHour = 12;
    SystemTimeToFileTime(&st, &ft);
    hFile = CreateFileW(InRoot(pszRelative), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    SetFileTime(hFile, NULL, NULL, &ft);
    CloseHandle(hFile);
}

/* Whether the line is still chosen a moment later. */
static BOOL ChooseLine(HWND hwndFiles, int iLine)
{
    int i;

    for (i = 0; i < 4 && FocusWindow() != hwndFiles; i++)
        Key(VK_TAB);
    SendMessageW(hwndFiles, LB_SETSEL, FALSE, -1);
    SendMessageW(hwndFiles, LB_SETSEL, TRUE, iLine);
    SendMessageW(hwndFiles, LB_SETCARETINDEX, (WPARAM)iLine, 0);
    Settle();
    return SendMessageW(hwndFiles, LB_GETSEL, (WPARAM)iLine, 0) > 0
        && SendMessageW(hwndFiles, LB_GETCARETINDEX, 0, 0) == iLine;
}

/* The title of the folder window a list is in, which has the path. */
static const WCHAR *FolderTitle(HWND hwndFiles)
{
    HWND hwnd = hwndFiles;

    while (hwnd != NULL && !(GetWindowLongW(hwnd, GWL_EXSTYLE) & WS_EX_MDICHILD))
        hwnd = GetParent(hwnd);
    return hwnd != NULL ? TextOf(hwnd) : L"";
}

/* Enter on a line of the file list, and the wait until the list has this line at the end. */
static BOOL EnterFolder(const WCHAR *pszLine, const WCHAR *pszLast)
{
    HWND hwndFiles = FindList(IDC_FILELIST);
    DWORD dwStart = GetTickCount(), dwEnter;
    WCHAR szFolder[TEXT_CCH];
    BOOL fAgain = FALSE;
    int iLine;

    /* The folder may still be on its way from the disk, or be read again: then the
       list is empty for a moment, and what was chosen in it is gone. */
    while ((iLine = LineNamed(hwndFiles, pszLine) - 1) < 0 || !ChooseLine(hwndFiles, iLine)
        || LineNamed(hwndFiles, pszLine) - 1 != iLine)
    {
        if (GetTickCount() - dwStart >= WAIT_MS)
        {
            ShowAll("no such line", hwndFiles);
            return FALSE;
        }
        Settle();
        hwndFiles = FindList(IDC_FILELIST);
    }

    lstrcpynW(szFolder, FolderTitle(hwndFiles), ARRAYSIZE(szFolder));
    dwEnter = GetTickCount();
    Key(VK_RETURN);

    do
    {
        Settle();
        hwndFiles = FindList(IDC_FILELIST);
        if (lstrcmpW(Plain(NameOf(hwndFiles, (int)SendMessageW(hwndFiles, LB_GETCOUNT, 0, 0))), pszLast) == 0)
            return TRUE;

        /* On a busy computer the list can be emptied to be read again just before the key comes: then it was for
           nothing. Still in the same folder after a while, it is pressed once more, and that is told. */
        if (!fAgain && GetTickCount() - dwEnter > 3000 && lstrcmpW(FolderTitle(hwndFiles), szFolder) == 0
            && (iLine = LineNamed(hwndFiles, pszLine) - 1) >= 0 && ChooseLine(hwndFiles, iLine))
        {
            fAgain = TRUE;
            printf("  Enter on \"%ls\" once more\n", pszLine);
            Key(VK_RETURN);
        }
    } while (GetTickCount() - dwStart < WAIT_MS);

    ShowAll("not in this order", hwndFiles);
    return FALSE;
}

static BOOL IsSortedBy(UINT idCommand)
{
    HMENU hMenu = GetMenu(s_hwndFrame);
    int i;

    /* The marks are set when the menu opens. */
    for (i = 0; i < GetMenuItemCount(hMenu); i++)
    {
        if (GetMenuState(GetSubMenu(hMenu, i), idCommand, MF_BYCOMMAND) != (UINT)-1)
            SendMessageW(s_hwndFrame, WM_INITMENUPOPUP, (WPARAM)GetSubMenu(hMenu, i), MAKELPARAM(i, FALSE));
    }
    return (GetMenuState(hMenu, idCommand, MF_BYCOMMAND) & MF_CHECKED) != 0;
}

/* Ctrl+I and Tab are the same character, but not the same key. */
static void ctrl_i_sorts_by_size_and_tab_does_not(void)
{
    GoTo(FindList(IDC_FILELIST));
    CtrlKey('N');
    CHECK(IsSortedBy(IDM_BYNAME));
    Key(VK_TAB);
    GoTo(FindList(IDC_FILELIST));
    CHECK(IsSortedBy(IDM_BYNAME));
    CtrlKey('I');
    CHECK(IsSortedBy(IDM_BYSIZE));
    CHECK(StrStrW(MenuText(GetMenu(s_hwndFrame), IDM_BYSIZE, MF_BYCOMMAND), L"\tCtrl+I") != NULL);
    CtrlKey('T');
    CHECK(IsSortedBy(IDM_BYTYPE));
    CtrlKey('R');
    CHECK(IsSortedBy(IDM_BYFDATE));
    CtrlKey('N');
    CHECK(IsSortedBy(IDM_BYNAME));
}

/* ---- The columns ---- */

static const WCHAR *ColumnOrder(void)
{
    WCHAR *psz = NextBuffer();

    WritePrivateProfileStringW(NULL, NULL, NULL, IniFile());
    GetPrivateProfileStringW(L"Settings", L"ColumnOrder", L"usual", psz, TEXT_CCH, IniFile());
    return psz;
}

static BOOL BeginsWith(const WCHAR *pszText, const WCHAR *pszStart)
{
    return StrCmpNW(pszText, pszStart, lstrlenW(pszStart)) == 0;
}

static const WCHAR *LineName(HWND hwndFiles)
{
    const WCHAR *pszName = NameOf(hwndFiles, FocusedLine(hwndFiles));

    if (s_fShow)
        printf("    \"%ls\"\n", pszName);
    return pszName;
}

static void PressRight(void)
{
    PostMessageW(FocusWindow(), WM_KEYDOWN, VK_RIGHT, 1);
    Settle();
}

/* The mouse on a heading: from the middle of this one to the middle of that one, both counted from 1. */
static void DragHeading(HWND hwndHeads, int iFrom, int iTo)
{
    IAccessible *pacc = Accessible(hwndHeads);
    POINT apt[2];
    int i;

    CHECK(pacc != NULL);
    if (pacc == NULL)
        return;

    for (i = 0; i < 2; i++)
    {
        VARIANT var;
        long x = 0, y = 0, cx = 0, cy = 0;

        var.vt = VT_I4;
        var.lVal = i ? iTo : iFrom;
        CHECK(IAccessible_accLocation(pacc, &x, &y, &cx, &cy, var) == S_OK);
        apt[i].x = x + cx / 2 + (iTo > iFrom ? i * cx / 4 : -i * cx / 4);
        apt[i].y = y + cy / 2;
        ScreenToClient(hwndHeads, &apt[i]);
    }
    IAccessible_Release(pacc);

    PostMessageW(hwndHeads, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(apt[0].x, apt[0].y));
    if (iFrom != iTo)
    {
        PostMessageW(hwndHeads, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM((apt[0].x + apt[1].x) / 2, apt[0].y));
        PostMessageW(hwndHeads, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(apt[1].x, apt[1].y));
    }
    PostMessageW(hwndHeads, WM_LBUTTONUP, 0, MAKELPARAM(apt[1].x, apt[1].y));
    Settle();
}

/*
 * A line is told whole until Right Arrow is pressed; then the columns are gone
 * through one by one, and up and down stays in the column. Their order changes
 * only while it is asked for, with the keys and with the mouse.
 */
static void the_columns_are_gone_through_and_arranged_only_on_purpose(void)
{
    HWND hwndFiles, hwndHeads;
    int i;

    Command(IDM_VDETAILS);
    hwndFiles = FindList(IDC_FILELIST);
    hwndHeads = GetDlgItem(GetParent(hwndFiles), IDC_HEADS);
    CHECK(IsWindowVisible(hwndHeads));
    CHECK(SendMessageW(hwndHeads, HDM_GETITEMCOUNT, 0, 0) == 5);
    CHECK(ChooseLine(hwndFiles, 3));
    CHECK(BeginsWith(LineName(hwndFiles), L"hello.txt, 11 bytes, "));
    CHECK(StrStrW(LineName(hwndFiles), L", 4 of 5") != NULL);

    Key(VK_RIGHT);
    CHECK_STR(LineName(hwndFiles), L"Size, 11 bytes");
    Key(VK_DOWN);
    CHECK_STR(LineName(hwndFiles), L"0 bytes, second.txt, 5 of 5");
    Key(VK_UP);
    CHECK_STR(LineName(hwndFiles), L"11 bytes, hello.txt, 4 of 5");

    /* Selecting one by one, a column says whether its file is selected as well. */
    Command(IDM_MARKMODE);
    Key(VK_DOWN);
    CHECK_STR(LineName(hwndFiles), L"not selected, 0 bytes, second.txt, 5 of 5");
    Key(VK_ESCAPE);
    Key(VK_UP);
    CHECK_STR(LineName(hwndFiles), L"11 bytes, hello.txt, 4 of 5");
    WithShift(PressRight);
    CHECK_STR(ColumnOrder(), L"usual");
    CHECK(ChooseLine(hwndFiles, 3));
    Key(VK_LEFT);
    CHECK_STR(LineName(hwndFiles), L"Name, hello.txt");
    Key(VK_LEFT);
    CHECK_STR(LineName(hwndFiles), L"Name, hello.txt, first column");
    Key(VK_DOWN);
    CHECK(BeginsWith(LineName(hwndFiles), L"second.txt, 0 bytes, "));

    /* The keyboard never comes to the headings. */
    for (i = 0; i < 4; i++)
    {
        Key(VK_TAB);
        CHECK(FocusWindow() != hwndHeads);
    }
    GoTo(hwndFiles);
    CHECK(ChooseLine(hwndFiles, 3));

    DragHeading(hwndHeads, 2, 3);
    CHECK_STR(ColumnOrder(), L"usual");
    DragHeading(hwndHeads, 2, 2);
    CHECK(IsSortedBy(IDM_BYSIZE));
    CtrlKey('N');
    CHECK(ChooseLine(hwndFiles, 3));

    Command(IDM_COLUMNSARRANGE);
    CHECK(StrStrW(LineName(hwndFiles), L"Size, column 2 of 5") != NULL);
    WithShift(PressRight);
    CHECK_STR(LineName(hwndFiles), L"Size, column 3 of 5");
    CHECK_STR(ColumnOrder(), L"DSTA");
    DragHeading(hwndHeads, 4, 2);
    CHECK_STR(ColumnOrder(), L"TDSA");
    DragHeading(hwndHeads, 1, 3);
    CHECK_STR(ColumnOrder(), L"TDSA");

    Command(IDM_ESCAPE);
    CHECK(BeginsWith(LineName(hwndFiles), L"Columns set, Time, "));
    WithShift(PressRight);
    CHECK_STR(ColumnOrder(), L"TDSA");
    Command(IDM_COLUMNSUSUAL);
    CHECK_STR(ColumnOrder(), L"usual");
    CHECK(BeginsWith(LineName(hwndFiles), L"hello.txt, 11 bytes, "));
    Command(IDM_VNAME);
}

/* The section of winfile.ini with the order of the folders, as one line. */
static const WCHAR *SortSection(void)
{
    WCHAR *psz = NextBuffer();
    DWORD cch, i;

    WritePrivateProfileStringW(NULL, NULL, NULL, InRoot(L"settings\\Microsoft\\WinFile\\winfile.ini"));
    cch = GetPrivateProfileSectionW(L"FolderSort", psz, TEXT_CCH, InRoot(L"settings\\Microsoft\\WinFile\\winfile.ini"));
    for (i = 0; i + 1 < cch; i++)
    {
        if (psz[i] == L'\0')
            psz[i] = L' ';
    }
    if (s_fShow)
        printf("    \"%ls\"\n", psz);
    return psz;
}

/* By date the newest comes first, so the old file goes from the first place to the last. */
static HWND FindDeleteDialog(void)
{
    DWORD dwStart = GetTickCount();
    HWND hwnd = NULL;

    while (GetTickCount() - dwStart < WAIT_MS)
    {
        while ((hwnd = FindWindowExW(NULL, hwnd, L"#32770", NULL)) != NULL)
        {
            if (GetWindowThreadProcessId(hwnd, NULL) == s_pi.dwThreadId && IsWindowVisible(hwnd))
                return hwnd;
        }
        Sleep(50);
    }
    return NULL;
}

static WCHAR s_szTitle[64];
static WCHAR s_szQuestion[TEXT_CCH];

static HWND OpenDeleteDialog(void)
{
    HWND hwnd;

    PostMessageW(s_hwndFrame, WM_COMMAND, IDM_DELETE, 0);
    hwnd = FindDeleteDialog();
    CHECK(hwnd != NULL);
    Settle();
    s_szTitle[0] = L'\0';
    GetWindowTextW(hwnd, s_szTitle, 64);
    lstrcpynW(s_szQuestion, TextOf(GetDlgItem(hwnd, IDD_DIR)), TEXT_CCH);

    /* In the box with the names, Space for OK took them away. */
    CHECK(FocusWindow() == GetDlgItem(hwnd, IDOK));
    return hwnd;
}

static void AskToDelete(void)
{
    HWND hwnd = OpenDeleteDialog();

    /* Of what is typed in by hand it knows nothing. */
    CHECK(StrChrW(s_szQuestion, L'?') != NULL);
    PostMessageW(GetDlgItem(hwnd, IDD_FROM), WM_CHAR, L'x', 1);
    Settle();
    CHECK(StrChrW(TextOf(GetDlgItem(hwnd, IDD_DIR)), L'?') == NULL);
    PostMessageW(hwnd, WM_COMMAND, IDCANCEL, 0);
    Settle();
}

static void SayYesToDelete(void)
{
    PostMessageW(OpenDeleteDialog(), WM_COMMAND, IDOK, 0);
}

/* It is only asked for: what is deleted here would lie in the Recycle Bin of whoever runs the tests. */
static void deleting_for_good_says_so(void)
{
    AskToDelete();
    CHECK_STR(s_szTitle, L"Delete");
    WithShift(AskToDelete);
    CHECK_STR(s_szTitle, L"Delete for Good");
}

/* Goes on with the folders of the one below, which calls it. */
static void all_folders_can_be_sorted_like_this_one(void)
{
    CHECK(EnterFolder(L"Alpha, folder", L"third.txt"));
    CHECK(EnterFolder(L"Other, folder", L"new.txt"));
    Command(IDM_BYNAME);
    CHECK(EnterFolder(L"Up one folder", L"third.txt"));
    Command(IDM_BYDATE);
    Command(IDM_SORTALL);
    CHECK_STR(SortSection(), L"All=3");
    CHECK(EnterFolder(L"Other, folder", L"b-old.txt"));

    /* One can still have its own, by name too. */
    Command(IDM_BYNAME);
    CHECK(StrStrW(SortSection(), L"=0") != NULL);
    CHECK(EnterFolder(L"Up one folder", L"a-old.txt"));
    CHECK(EnterFolder(L"Other, folder", L"new.txt"));
    CHECK(EnterFolder(L"Up one folder", L"a-old.txt"));

    Command(IDM_BYNAME);
    Command(IDM_SORTALL);
    CHECK(SortSection()[0] == L'\0');
    CHECK(EnterFolder(L"Up one folder", L"second.txt"));
}

static void each_folder_keeps_the_order_it_was_sorted_in(void)
{
    const WCHAR *pszKept;

    MakeOldFile(L"files\\Alpha\\a-old.txt", 2001);
    MakeOldFile(L"files\\Alpha\\Inner\\b-old.txt", 2001);
    MakeFile(L"files\\Alpha\\Inner\\new.txt", "");

    /* The test before may have ended in it already. */
    if (LineNamed(FindList(IDC_FILELIST), L"Inner, folder") == 0)
        CHECK(EnterFolder(L"Alpha, folder", L"third.txt"));
    CHECK(EnterFolder(L"Inner, folder", L"new.txt"));
    CHECK(EnterFolder(L"Up one folder", L"third.txt"));
    CHECK(SortSection()[0] == L'\0');

    Command(IDM_BYDATE);
    CHECK_STR(Plain(NameOf(FindList(IDC_FILELIST), 4)), L"a-old.txt");
    pszKept = SortSection();
    CHECK(StrStrW(pszKept, L"=3") != NULL);
    CHECK(StrStrIW(pszKept, L"Alpha") == NULL);

    /* The next folder has an order of its own, and this one still has its own after it. */
    CHECK(EnterFolder(L"Inner, folder", L"new.txt"));
    Command(IDM_BYDATE);
    CHECK_STR(Plain(NameOf(FindList(IDC_FILELIST), 3)), L"b-old.txt");
    CHECK(EnterFolder(L"Up one folder", L"a-old.txt"));

    /* Read again, as when a file is added. */
    Command(IDM_REFRESH);
    CHECK_STR(Plain(NameOf(FindList(IDC_FILELIST), 4)), L"a-old.txt");

    /* A folder keeps its order under another name. The one that was gone into last
       is File Manager's current directory, so it is renamed from further up. */
    CHECK(EnterFolder(L"Up one folder", L"second.txt"));
    CHECK(MoveFileW(InRoot(L"files\\Alpha\\Inner"), InRoot(L"files\\Alpha\\Other")));
    CHECK(EnterFolder(L"Alpha, folder", L"a-old.txt"));
    CHECK(EnterFolder(L"Other, folder", L"b-old.txt"));

    /* By name is how all begin, so nothing is kept for it. */
    Command(IDM_BYNAME);
    CHECK_STR(Plain(NameOf(FindList(IDC_FILELIST), 3)), L"new.txt");
    CHECK(EnterFolder(L"Up one folder", L"a-old.txt"));
    Command(IDM_BYNAME);
    CHECK(SortSection()[0] == L'\0');
    CHECK(EnterFolder(L"Up one folder", L"second.txt"));

    all_folders_can_be_sorted_like_this_one();
}

/* Both are in the list, and the first comes before the other. */
static BOOL IsBefore(const WCHAR *pszFirst, const WCHAR *pszOther)
{
    int iFirst = LineNamed(FindList(IDC_FILELIST), pszFirst);

    return iFirst > 0 && iFirst < LineNamed(FindList(IDC_FILELIST), pszOther);
}

static void files_can_come_before_folders(void)
{
    if (LineNamed(FindList(IDC_FILELIST), L"Alpha, folder") == 0)
        CHECK(EnterFolder(L"Up one folder", L"second.txt"));
    CreateDirectoryW(InRoot(L"files\\Zoo"), NULL);
    CreateDirectoryW(InRoot(L"files\\Zoo\\Deep"), NULL);
    MakeFile(L"files\\Zoo\\cage.txt", "");
    Command(IDM_REFRESH);
    GoTo(FindList(IDC_FILELIST));
    Command(IDM_BYDATE);
    CHECK(!IsSortedBy(IDM_FILESFIRST));
    CHECK(IsBefore(L"Alpha, folder", L"second.txt"));

    Command(IDM_FILESFIRST);
    CHECK(IsSortedBy(IDM_FILESFIRST));
    CHECK(IsBefore(L"second.txt", L"Alpha, folder"));
    CHECK(GetPrivateProfileIntW(L"Settings", L"FilesFirst", 0, InRoot(L"settings\\Microsoft\\WinFile\\winfile.ini")) == 1);
    Command(IDM_BYNAME);
    CHECK(IsBefore(L"second.txt", L"Alpha, folder"));

    /* In a folder opened after that as well, and the way up is still the first. */
    CHECK(EnterFolder(L"Zoo, folder", L"Deep, folder"));
    CHECK(LineNamed(FindList(IDC_FILELIST), L"Up one folder") == 1);
    CHECK(LineNamed(FindList(IDC_FILELIST), L"cage.txt") == 2);
    CHECK(EnterFolder(L"Up one folder", L"Zoo, folder"));
    CHECK(IsBefore(L"second.txt", L"Alpha, folder"));

    Command(IDM_FILESFIRST);
    CHECK(!IsSortedBy(IDM_FILESFIRST));
    CHECK(IsBefore(L"Alpha, folder", L"second.txt"));

    DeleteFileW(InRoot(L"files\\Zoo\\cage.txt"));
    RemoveDirectoryW(InRoot(L"files\\Zoo\\Deep"));
    RemoveDirectoryW(InRoot(L"files\\Zoo"));
    Command(IDM_REFRESH);
}

/* The second File Manager's message box, on the desktop of the tests. */
static HWND FindBoxOf(DWORD idProcess)
{
    HWND hwnd = NULL;
    DWORD idOwner;

    while ((hwnd = FindWindowExW(NULL, hwnd, L"#32770", NULL)) != NULL)
    {
        GetWindowThreadProcessId(hwnd, &idOwner);
        if (idOwner == idProcess)
            return hwnd;
    }
    return NULL;
}

/*
 * While PMShell is the shell, Windows starts File Manager for a drive. If
 * that gave a drive without a disc back to Windows, it would start File
 * Manager for it, and so on without end.
 */
static void a_folder_that_is_not_there_is_told_and_not_started(void)
{
    WCHAR szCommand[2 * MAX_PATH + 32];
    WCHAR szDesktop[64];
    PROCESS_INFORMATION pi;
    STARTUPINFOW si;
    DWORD dwStart = GetTickCount();
    HWND hwndBox = NULL;

    wnsprintfW(szDesktop, 64, L"winfile-tests-%u", GetCurrentProcessId());
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.lpDesktop = szDesktop;
    wnsprintfW(szCommand, ARRAYSIZE(szCommand), L"\"%s\" /folder \"%s\"", s_szExe, InRoot(L"not there"));
    CHECK(CreateProcessW(s_szExe, szCommand, NULL, NULL, FALSE, 0, NULL, s_szRoot, &si, &pi));

    while (hwndBox == NULL && GetTickCount() - dwStart < WAIT_MS)
    {
        Sleep(50);
        hwndBox = FindBoxOf(pi.dwProcessId);
    }

    CHECK(hwndBox != NULL);
    if (hwndBox != NULL)
        PostMessageW(hwndBox, WM_CLOSE, 0, 0);
    CHECK(WaitForSingleObject(pi.hProcess, 5000) == WAIT_OBJECT_0);

    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

/* ---- Running ---- */

static BOOL CALLBACK FindFrameProc(HWND hwnd, LPARAM lParam)
{
    WCHAR szClass[64];
    DWORD idProcess;

    GetWindowThreadProcessId(hwnd, &idProcess);
    GetClassNameW(hwnd, szClass, 64);
    if (idProcess == s_pi.dwProcessId && lstrcmpW(szClass, L"WFS_Frame") == 0 && IsWindowVisible(hwnd))
    {
        *(HWND *)lParam = hwnd;
        return FALSE;
    }
    return TRUE;
}

static BOOL CALLBACK FindSecondProc(HWND hwnd, LPARAM lParam)
{
    HWND *phwnd = (HWND *)lParam;
    WCHAR szClass[64];
    DWORD idProcess;

    GetWindowThreadProcessId(hwnd, &idProcess);
    GetClassNameW(hwnd, szClass, 64);
    if (idProcess != s_idSecond || (lstrcmpW(szClass, L"WFS_Frame") != 0 && lstrcmpW(szClass, L"WFS_Network") != 0) ||
        !IsWindowVisible(hwnd))
        return TRUE;
    *phwnd = hwnd;
    return FALSE;
}

/* It went to the last folder on the way that is not hidden: %appdata% ended in the user's folder. */
static void a_folder_inside_a_hidden_one_opens(void)
{
    WCHAR szCommand[2 * MAX_PATH + 32];
    WCHAR szDesktop[64];
    WCHAR szTitle[2 * MAX_PATH] = L"";
    PROCESS_INFORMATION pi;
    STARTUPINFOW si;
    HWND hwndFrame = NULL;
    DWORD dwStart = GetTickCount();
    int i;

    CreateDirectoryW(InRoot(L"files\\Alpha\\secret"), NULL);
    CreateDirectoryW(InRoot(L"files\\Alpha\\secret\\deep"), NULL);
    SetFileAttributesW(InRoot(L"files\\Alpha\\secret"), FILE_ATTRIBUTE_HIDDEN);

    wnsprintfW(szDesktop, 64, L"winfile-tests-%u", GetCurrentProcessId());
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.lpDesktop = szDesktop;
    wnsprintfW(szCommand, ARRAYSIZE(szCommand), L"\"%s\" /folder \"%s\"", s_szExe,
        InRoot(L"files\\Alpha\\secret\\deep"));
    CHECK(CreateProcessW(s_szExe, szCommand, NULL, NULL, FALSE, 0, NULL, s_szRoot, &si, &pi));
    s_idSecond = pi.dwProcessId;

    while (hwndFrame == NULL && GetTickCount() - dwStart < WAIT_MS)
    {
        Sleep(50);
        EnumDesktopWindows(GetThreadDesktop(GetCurrentThreadId()), FindSecondProc, (LPARAM)&hwndFrame);
    }
    CHECK(hwndFrame != NULL);

    /* It says the right folder at first; the tree is read after that. */
    for (i = 0; i < 20; i++)
    {
        Sleep(100);
        SendMessageW(hwndFrame, WM_GETTEXT, ARRAYSIZE(szTitle), (LPARAM)szTitle);
        if (StrStrIW(szTitle, L"secret\\deep\\") == NULL && i > 5)
            break;
    }
    if (s_fShow)
        printf("    \"%ls\"\n", szTitle);
    CHECK(StrStrIW(szTitle, L"secret\\deep\\") != NULL);

    PostMessageW(hwndFrame, WM_CLOSE, 0, 0);
    CHECK(WaitForSingleObject(pi.hProcess, 5000) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    SetFileAttributesW(InRoot(L"files\\Alpha\\secret"), FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryW(InRoot(L"files\\Alpha\\secret\\deep"));
    RemoveDirectoryW(InRoot(L"files\\Alpha\\secret"));
}

/* Starts another File Manager so, and tells where its keyboard is when the folders have been read. */
static HWND StartSecond(const WCHAR *pszArguments, PROCESS_INFORMATION *ppi, HWND *phwndFocus)
{
    WCHAR szCommand[2 * MAX_PATH + 32];
    WCHAR szDesktop[64];
    STARTUPINFOW si;
    GUITHREADINFO gui;
    HWND hwndFrame = NULL;
    DWORD dwStart = GetTickCount();

    /* Where this thread is: hidden, but for --seen. */
    GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, szDesktop, sizeof(szDesktop), NULL);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.lpDesktop = szDesktop;
    wnsprintfW(szCommand, ARRAYSIZE(szCommand), L"\"%s\" %s", s_szExe, pszArguments);
    CHECK(CreateProcessW(s_szExe, szCommand, NULL, NULL, FALSE, 0, NULL, s_szRoot, &si, ppi));
    s_idSecond = ppi->dwProcessId;

    while (hwndFrame == NULL && GetTickCount() - dwStart < WAIT_MS)
    {
        Sleep(50);
        EnumDesktopWindows(GetThreadDesktop(GetCurrentThreadId()), FindSecondProc, (LPARAM)&hwndFrame);
    }
    CHECK(hwndFrame != NULL);

    Sleep(1000);
    ZeroMemory(&gui, sizeof(gui));
    gui.cbSize = sizeof(gui);
    CHECK(GetGUIThreadInfo(GetWindowThreadProcessId(hwndFrame, NULL), &gui));
    *phwndFocus = gui.hwndFocus;
    return hwndFrame;
}

static void StopSecond(HWND hwndFrame, PROCESS_INFORMATION *ppi)
{
    PostMessageW(hwndFrame, WM_CLOSE, 0, 0);
    CHECK(WaitForSingleObject(ppi->hProcess, 5000) == WAIT_OBJECT_0);
    TerminateProcess(ppi->hProcess, 1);
    CloseHandle(ppi->hThread);
    CloseHandle(ppi->hProcess);
}

static BOOL IsDriveBar(HWND hwnd)
{
    WCHAR szClass[64] = L"";

    GetClassNameW(hwnd, szClass, ARRAYSIZE(szClass));
    if (s_fShow)
        printf("    focus on \"%ls\"\n", szClass);
    return lstrcmpiW(szClass, L"WFS_Drives") == 0;
}

/* Windows+E in PMShell: Explorer begins at This PC, and this is what File Manager has for it. */
static void it_can_start_at_the_drives(void)
{
    PROCESS_INFORMATION pi;
    HWND hwndFocus;
    HWND hwndFrame = StartSecond(L"/drives", &pi, &hwndFocus);

    CHECK(IsDriveBar(hwndFocus));
    StopSecond(hwndFrame, &pi);
}

/* The keyboard begins in the files, so who looks at the drives has not been there. */
static void the_labels_are_there_from_the_start(void)
{
    PROCESS_INFORMATION pi;
    WCHAR szExpected[TEXT_CCH];
    const WCHAR *psz;
    HWND hwndFrame, hwndFocus, hwndDrives;

    hwndFrame = StartSecond(L"", &pi, &hwndFocus);
    CHECK(!IsDriveBar(hwndFocus));
    hwndDrives = FindWindowExW(hwndFrame, NULL, L"WFS_Drives", NULL);
    CHECK(hwndDrives != NULL);
    if (s_fShow)
        printf("    \"%ls\"\n", NameOf(hwndDrives, 0));
    psz = StrStrIW(NameOf(hwndDrives, 0), L"drive ");
    CHECK(psz != NULL);
    if (psz != NULL)
    {
        ExpectedDrive(psz[6], szExpected);
        CHECK(StrCmpNW(NameOf(hwndDrives, 0), szExpected, lstrlenW(szExpected)) == 0);
    }
    StopSecond(hwndFrame, &pi);
}

/* The folder that was chosen on F3 for Windows+E. */
static void it_can_start_in_a_chosen_folder(void)
{
    WCHAR szArguments[MAX_PATH + 16];
    WCHAR szTitle[2 * MAX_PATH] = L"";
    WCHAR szDrive[MAX_PATH];
    PROCESS_INFORMATION pi;
    HWND hwndFocus, hwndFrame;

    wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/start \"%s\"", InRoot(L"files\\Beta\\chosen"));

    /* One where the first File Manager is not. */
    CreateDirectoryW(InRoot(L"files\\Beta\\chosen"), NULL);
    MakeFile(L"files\\Beta\\chosen\\one.txt", "");
    hwndFrame = StartSecond(szArguments, &pi, &hwndFocus);
    SendMessageW(hwndFrame, WM_GETTEXT, ARRAYSIZE(szTitle), (LPARAM)szTitle);
    CHECK(StrStrIW(szTitle, L"files\\Beta\\chosen\\") != NULL);
    CHECK(GetDlgCtrlID(hwndFocus) == IDC_FILELIST);
    StopSecond(hwndFrame, &pi);
    DeleteFileW(InRoot(L"files\\Beta\\chosen\\one.txt"));
    RemoveDirectoryW(InRoot(L"files\\Beta\\chosen"));

    /* The top of a drive: that of Windows, which is not C everywhere. */
    GetWindowsDirectoryW(szDrive, ARRAYSIZE(szDrive));
    PathStripToRootW(szDrive);
    wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/start \"%s\"", szDrive);
    hwndFrame = StartSecond(szArguments, &pi, &hwndFocus);
    SendMessageW(hwndFrame, WM_GETTEXT, ARRAYSIZE(szTitle), (LPARAM)szTitle);
    StrCatBuffW(szDrive, L"*.*", ARRAYSIZE(szDrive));
    CHECK(StrStrIW(szTitle, szDrive) != NULL);
    CHECK(GetDlgCtrlID(hwndFocus) == IDC_FILELIST);
    StopSecond(hwndFrame, &pi);

    /* It is not there now: no message, and no empty window. */
    wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/start \"%s\"", InRoot(L"not there"));
    hwndFrame = StartSecond(szArguments, &pi, &hwndFocus);
    CHECK(IsDriveBar(hwndFocus));
    StopSecond(hwndFrame, &pi);
}

/* The one line that is chosen, with the keyboard on it. */
static void CheckOnlyChosen(HWND hwndFiles, const WCHAR *pszBegin)
{
    int iLine = (int)SendMessageW(hwndFiles, LB_GETCARETINDEX, 0, 0);

    CHECK(GetDlgCtrlID(hwndFiles) == IDC_FILELIST);
    CHECK(StrCmpNW(Plain(NameOf(hwndFiles, iLine + 1)), pszBegin, lstrlenW(pszBegin)) == 0);
    CHECK(SendMessageW(hwndFiles, LB_GETSELCOUNT, 0, 0) == 1);
    CHECK(SendMessageW(hwndFiles, LB_GETSEL, iLine, 0) > 0);
}

static BOOL GoesByItself(const WCHAR *pszArguments)
{
    WCHAR szCommand[2 * MAX_PATH + 32];
    WCHAR szDesktop[64];
    PROCESS_INFORMATION pi;
    STARTUPINFOW si;
    BOOL fGone;

    GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, szDesktop, sizeof(szDesktop), NULL);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.lpDesktop = szDesktop;
    wnsprintfW(szCommand, ARRAYSIZE(szCommand), L"\"%s\" %s", s_szExe, pszArguments);
    CHECK(CreateProcessW(s_szExe, szCommand, NULL, NULL, FALSE, 0, NULL, s_szRoot, &si, &pi));

    fGone = WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0;
    if (!fGone)
        TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return fGone;
}

/* TRUE if it has gone by itself: another one was there already. It asks that one for two seconds at most, which a busy
   computer may not keep: then once more, and that is told. */
static BOOL IsNotNeeded(const WCHAR *pszArguments)
{
    if (GoesByItself(pszArguments))
        return TRUE;
    printf("  \"%ls\" was asked for once more\n", pszArguments);
    return GoesByItself(pszArguments);
}

static HWND FocusOf(HWND hwndFrame)
{
    GUITHREADINFO gui;

    ZeroMemory(&gui, sizeof(gui));
    gui.cbSize = sizeof(gui);
    GetGUIThreadInfo(GetWindowThreadProcessId(hwndFrame, NULL), &gui);
    return gui.hwndFocus;
}

/* On the last one it did nothing. The settings may bring back more than one, so it is pressed until none is left. */
static void ctrl_w_closes_the_windows_and_then_file_manager(void)
{
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwndFrame, hwndClient, hwnd;
    int cWindows = 0, cPressed = 0;

    hwndFrame = StartSecond(L"/drives", &pi, &hwndFocus);
    s_pi = pi;
    hwndClient = FindWindowExW(hwndFrame, NULL, L"MDICLIENT", NULL);
    for (hwnd = GetWindow(hwndClient, GW_CHILD); hwnd != NULL; hwnd = GetWindow(hwnd, GW_HWNDNEXT))
        cWindows += GetWindow(hwnd, GW_OWNER) == NULL;

    do
    {
        CtrlKey('W');
        cPressed++;
    }
    while (WaitForSingleObject(pi.hProcess, 1500) != WAIT_OBJECT_0 && cPressed < cWindows + 2);

    s_pi = piFirst;
    if (s_fShow || cPressed != cWindows)
        printf("    %d windows, pressed %d times\n", cWindows, cPressed);
    CHECK(cPressed == cWindows);
    CHECK(WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

static HWND s_hwndNewList;
static LONG s_aidNewLines[16];
static int  s_cNewLines;

static void CALLBACK NewListProc(HWINEVENTHOOK hHook, DWORD dwEvent, HWND hwnd, LONG idObject, LONG idChild,
    DWORD idThread, DWORD dwTime)
{
    WCHAR szClass[64];

    (void)hHook, (void)dwEvent, (void)idThread, (void)dwTime;
    GetClassNameW(hwnd, szClass, 64);
    if (idObject != (LONG)OBJID_CLIENT || idChild == 0 || GetDlgCtrlID(hwnd) != IDC_FILELIST ||
        StrStrIW(szClass, L"ListBox") == NULL || s_cNewLines == (int)ARRAYSIZE(s_aidNewLines))
        return;
    s_hwndNewList = hwnd;
    s_aidNewLines[s_cNewLines++] = idChild;
}

/* The keyboard came into the list before its files did, and each line on the way was read: three times the same, or
   "Up one folder, not selected" first. */
static void a_new_window_tells_only_the_line_it_begins_on(void)
{
    WCHAR szCommand[2 * MAX_PATH + 32], szDesktop[64];
    PROCESS_INFORMATION pi;
    STARTUPINFOW si;
    HWINEVENTHOOK hHook;
    DWORD dwStart;
    MSG msg;
    int i, iLine;

    GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, szDesktop, sizeof(szDesktop), NULL);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.lpDesktop = szDesktop;
    wnsprintfW(szCommand, ARRAYSIZE(szCommand), L"\"%s\" \"%s\"", s_szExe, InRoot(L"files\\Alpha"));
    CHECK(CreateProcessW(s_szExe, szCommand, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, s_szRoot, &si, &pi));
    s_cNewLines = 0;
    hHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, NULL, NewListProc, pi.dwProcessId, 0,
        WINEVENT_OUTOFCONTEXT);
    ResumeThread(pi.hThread);

    dwStart = GetTickCount();
    while (GetTickCount() - dwStart < 3000)
    {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
            DispatchMessageW(&msg);
        Sleep(10);
    }
    UnhookWinEvent(hHook);

    CHECK(s_cNewLines > 0);
    iLine = (int)SendMessageW(s_hwndNewList, LB_GETCARETINDEX, 0, 0);
    for (i = 0; i < s_cNewLines; i++)
    {
        if (s_fShow)
            printf("    told line %ld, is on %d\n", s_aidNewLines[i], iLine + 1);
        CHECK(s_aidNewLines[i] == iLine + 1);
    }

    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

/* The line the keyboard rests on in the Network window. */
static const WCHAR *NetworkLine(void)
{
    HWND hwndList = GetDlgItem(s_hwndFrame, IDC_NET_LIST);
    DWORD dwStart = GetTickCount();
    int i;

    /* When a message has just closed, Windows takes a moment to give the keyboard back. */
    while (FocusWindow() != hwndList && GetTickCount() - dwStart < WAIT_MS)
        Sleep(10);
    CHECK(FocusWindow() == hwndList);
    i = (int)SendMessageW(hwndList, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED | LVNI_FOCUSED);
    CHECK(i >= 0);
    return NameOf(hwndList, i + 1);
}

/* Windows shows this dialog once at a time for all programs, and otherwise does nothing: the tests of another build may
   have it open, so it is asked for again. */
static HWND OpenDriveDialog(void)
{
    HWND hwnd = s_hwndFrame;
    int i;

    for (i = 0; i < 200 && (hwnd == s_hwndFrame || !IsWindowVisible(hwnd)); i++)
    {
        if (i % 20 == 0 && hwnd == s_hwndFrame && IsWindowEnabled(s_hwndFrame))
            PostMessageW(s_hwndFrame, WM_COMMAND, IDC_NET_DRIVE, 0);
        Sleep(50);
        hwnd = GetLastActivePopup(s_hwndFrame);
    }
    return hwnd;
}

static void WaitUntilGone(HWND hwnd)
{
    DWORD dwStart = GetTickCount();

    while (IsWindow(hwnd) && IsWindowVisible(hwnd) && GetTickCount() - dwStart < WAIT_MS)
        Sleep(50);
}

/* ---- A web server with a folder that everyone may see and one that asks who it is ---- */

typedef struct WEBPAGE { const char *pszPath, *pszHead, *pszBody; } WEBPAGE;

static const WEBPAGE c_aPages[] = {
    { "/music", "301 Moved\r\nLocation: /music/", "" },
    { "/music/", "200 OK", "<html><head><title>Index of /music</title></head><body><pre>"
        "<a href=\"?C=N;O=D\">Name</a> <a href=\"/\">Parent Directory</a>\n"
        "<a href=\"a%20song.mp3\">a song.mp3</a>  2026-12-06 07:22  2.5M  \n"
        "<a href=\"other/\">other/</a>  2026-12-07 07:22    -  \n"
        "<a href=\"secret/\">secret/</a>  2026-12-08 07:22    -  \n"
        "<a href=\"plain/\">plain/</a>  2026-12-09 07:22    -  \n</pre></body></html>" },
    { "/music/other/", "200 OK", "<title>Index of /music/other</title><a href=\"../\">../</a>\n<a href=\"b.txt\">b.txt</a>\n" },
    { "/music/plain/", "200 OK", "<p>Hello</p>" },
    { "/music/other/b.txt", "200 OK", "Hello" },
    { "/music/secret/", "200 OK", "<title>Index of /music/secret</title><a href=\"c.txt\">c.txt</a>\n" },
    { "PROPFIND /secretdav/", "207 Multi-Status", "<?xml version=\"1.0\"?><D:multistatus xmlns:D=\"DAV:\">"
        "<D:response><D:href>/secretdav/</D:href><D:propstat><D:prop><D:resourcetype><D:collection/></D:resourcetype>"
        "</D:prop></D:propstat></D:response>"
        "<D:response><D:href>/secretdav/a%20&amp;%20b.txt</D:href><D:propstat><D:prop><D:resourcetype/>"
        "<D:getcontentlength>5</D:getcontentlength><D:getlastmodified>Wed, 30 Dec 2026 12:00:00 GMT</D:getlastmodified>"
        "</D:prop></D:propstat></D:response>"
        "<D:response><D:href>http://inside:8080/secretdav/caf%C3%A9/</D:href><D:propstat><D:prop><D:resourcetype>"
        "<D:collection/></D:resourcetype></D:prop></D:propstat></D:response></D:multistatus>" },
    { "PROPFIND /secretdav/caf%C3%A9/", "207 Multi-Status", "<multistatus xmlns=\"DAV:\"><response>"
        "<href>/secretdav/caf%C3%A9/</href><propstat><prop><resourcetype><collection/></resourcetype></prop></propstat>"
        "</response></multistatus>" },
    { "/secretdav/a%20&%20b.txt", "200 OK", "Hello" }
};

static SOCKET s_hWeb = INVALID_SOCKET;

static DWORD WINAPI WebThread(void *pv)
{
    char szAsk[4096], szAnswer[4096];
    SOCKET h;

    (void)pv;
    while ((h = accept(s_hWeb, NULL, NULL)) != INVALID_SOCKET)
    {
        const WEBPAGE *pPage = NULL;
        const char *pszHead = "404 Not Found", *pszBody = "";
        char *pszAsked, *pszEnd;
        int cb = 0, cbMore, i;

        while (cb < (int)sizeof(szAsk) - 1 && (cbMore = recv(h, szAsk + cb, sizeof(szAsk) - 1 - cb, 0)) > 0)
        {
            cb += cbMore;
            szAsk[cb] = '\0';
            if (strstr(szAsk, "\r\n\r\n") != NULL)
                break;
        }
        szAsk[cb] = '\0';
        pszAsked = strncmp(szAsk, "GET ", 4) == 0 ? szAsk + 4 : szAsk;
        pszEnd = strstr(szAsk, " HTTP/");
        for (i = 0; pszEnd != NULL && i < (int)ARRAYSIZE(c_aPages); i++)
            if ((int)strlen(c_aPages[i].pszPath) == pszEnd - pszAsked &&
                strncmp(pszAsked, c_aPages[i].pszPath, pszEnd - pszAsked) == 0)
                pPage = &c_aPages[i];
        if (pPage != NULL && strstr(pPage->pszPath, "secret") != NULL && strstr(szAsk, "Basic Zm9vOmJhcg==") == NULL)
            pszHead = "401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"Test\"";     /* it wants foo and bar */
        else if (pPage != NULL)
            pszHead = pPage->pszHead, pszBody = pPage->pszBody;
        snprintf(szAnswer, sizeof(szAnswer), "HTTP/1.1 %s\r\nContent-Type: text/html\r\nContent-Length: %d\r\n"
            "Connection: close\r\n\r\n%s", pszHead, (int)strlen(pszBody), pszBody);
        send(h, szAnswer, (int)strlen(szAnswer), 0);
        shutdown(h, SD_SEND);
        while (recv(h, szAsk, sizeof(szAsk), 0) > 0)
            ;
        closesocket(h);
    }
    return 0;
}

/* Returns its port, or 0. */
static int Listen(SOCKET *ph, LPTHREAD_START_ROUTINE pfnThread)
{
    struct sockaddr_in sa;
    int cb = sizeof(sa);
    WSADATA wsa;

    ZeroMemory(&sa, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0 || (*ph = socket(AF_INET, SOCK_STREAM, 0)) == INVALID_SOCKET ||
        bind(*ph, (struct sockaddr *)&sa, sizeof(sa)) != 0 || listen(*ph, 8) != 0 ||
        getsockname(*ph, (struct sockaddr *)&sa, &cb) != 0)
        return 0;
    CloseHandle(CreateThread(NULL, 0, pfnThread, NULL, 0, NULL));
    return ntohs(sa.sin_port);
}

static const WCHAR *NetworkLine(void);

static BOOL WaitForNetworkLine(const WCHAR *pszLine)
{
    DWORD dwStart = GetTickCount();

    while (lstrcmpW(NetworkLine(), pszLine) != 0 && GetTickCount() - dwStart < WAIT_MS)
        Sleep(50);
    if (s_fShow)
        printf("    \"%ls\" in \"%ls\"\n", NetworkLine(), TextOf(s_hwndFrame));
    return lstrcmpW(NetworkLine(), pszLine) == 0;
}

static HWND WaitForNetworkQuestion(void)
{
    DWORD dwStart = GetTickCount();
    HWND hwnd;

    while (((hwnd = GetLastActivePopup(s_hwndFrame)) == s_hwndFrame || !IsWindowVisible(hwnd)) &&
        GetTickCount() - dwStart < WAIT_MS)
        Sleep(50);
    Sleep(200);
    return hwnd != s_hwndFrame ? hwnd : NULL;
}

static BOOL CALLBACK FillInWho(HWND hwnd, LPARAM lParam)
{
    WCHAR szClass[32];

    GetClassNameW(hwnd, szClass, 32);
    if (lstrcmpiW(szClass, L"Edit") == 0 && IsWindowVisible(hwnd))
        SendMessageW(hwnd, WM_SETTEXT, 0,
            (LPARAM)(GetWindowLongPtrW(hwnd, GWL_STYLE) & ES_PASSWORD ? (const WCHAR *)lParam : L"foo"));
    return TRUE;
}

static void AnswerWho(const WCHAR *pszPassword)
{
    HWND hwnd = WaitForNetworkQuestion();

    CHECK(hwnd != NULL);
    if (hwnd == NULL)
        return;
    Sleep(700);         /* nobody answers faster, and by then the list shows that it is waiting */
    if (pszPassword != NULL)
        EnumChildWindows(hwnd, FillInWho, (LPARAM)pszPassword);
    PostMessageW(hwnd, WM_COMMAND, pszPassword != NULL ? IDOK : IDCANCEL, 0);
    WaitUntilGone(hwnd);
}

static BOOL CALLBACK FillInName(HWND hwnd, LPARAM lParam)
{
    WCHAR szClass[32];

    GetClassNameW(GetParent(hwnd), szClass, 32);
    if (lstrcmpiW(szClass, L"ComboBox") != 0 || !IsWindowVisible(hwnd))
        return TRUE;
    GetClassNameW(hwnd, szClass, 32);
    if (lstrcmpiW(szClass, L"Edit") != 0)
        return TRUE;
    SendMessageW(hwnd, WM_SETTEXT, 0, lParam);
    return FALSE;
}

/* As by hand: the Save dialog of Windows 11 does not take what is only put there. */
static BOOL CALLBACK TypeName(HWND hwnd, LPARAM lParam)
{
    const WCHAR *psz = (const WCHAR *)lParam;
    WCHAR szClass[32];

    GetClassNameW(GetParent(hwnd), szClass, 32);
    if (lstrcmpiW(szClass, L"ComboBox") != 0 || !IsWindowVisible(hwnd))
        return TRUE;
    GetClassNameW(hwnd, szClass, 32);
    if (lstrcmpiW(szClass, L"Edit") != 0)
        return TRUE;
    SendMessageW(hwnd, EM_SETSEL, 0, -1);
    while (*psz != L'\0')
        SendMessageW(hwnd, WM_CHAR, *psz++, 1);
    return FALSE;
}

static BOOL CALLBACK ReadName(HWND hwnd, LPARAM lParam)
{
    WCHAR szClass[32];

    GetClassNameW(GetParent(hwnd), szClass, 32);
    if (lstrcmpiW(szClass, L"ComboBox") != 0 || !IsWindowVisible(hwnd))
        return TRUE;
    GetClassNameW(hwnd, szClass, 32);
    if (lstrcmpiW(szClass, L"Edit") != 0)
        return TRUE;
    SendMessageW(hwnd, WM_GETTEXT, MAX_PATH, lParam);
    return FALSE;
}

static DWORD SizeOfFile(const WCHAR *pszPath)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;

    return GetFileAttributesExW(pszPath, GetFileExInfoStandard, &fad) ? fad.nFileSizeLow : 0;
}

static BOOL WaitForNetworkText(const WCHAR *pszText)
{
    DWORD dwStart = GetTickCount();

    while (lstrcmpW(TextOf(GetDlgItem(s_hwndFrame, IDC_NET_STATUS)), pszText) != 0 && GetTickCount() - dwStart < WAIT_MS)
        Sleep(50);
    return lstrcmpW(TextOf(GetDlgItem(s_hwndFrame, IDC_NET_STATUS)), pszText) == 0;
}

/* In the dialog that asks where to: into the work folder. Then the whole file is there, and nothing else. */
static void CheckSaved(const WCHAR *pszSays, DWORD cb)
{
    WCHAR szSaved[MAX_PATH], szPart[MAX_PATH + 8], szName[MAX_PATH];
    DWORD dwStart;
    WIN32_FIND_DATAW fd;
    HWND hwnd = WaitForNetworkQuestion();

    PathCombineW(szSaved, s_szRoot, L"saved.bin");
    wnsprintfW(szPart, ARRAYSIZE(szPart), L"%s.*.part", szSaved);
    CHECK(hwnd != NULL);
    if (hwnd == NULL)
        return;
    /* The dialog puts in the name of the file itself, on some computers only a while after it has come up. */
    for (dwStart = GetTickCount(); GetTickCount() - dwStart < WAIT_MS; Sleep(50))
    {
        szName[0] = L'\0';
        EnumChildWindows(hwnd, ReadName, (LPARAM)szName);
        if (szName[0] != L'\0')
            break;
    }
    Sleep(300);
    EnumChildWindows(hwnd, TypeName, (LPARAM)szSaved);
    Sleep(300);
    EnumChildWindows(hwnd, ReadName, (LPARAM)szName);
    CHECK_STR(szName, szSaved);
    PostMessageW(hwnd, WM_COMMAND, IDOK, 0);
    CHECK(WaitForNetworkText(pszSays));
    CHECK(SizeOfFile(szSaved) == cb);
    CHECK(FindFirstFileW(szPart, &fd) == INVALID_HANDLE_VALUE);
    DeleteFileW(szSaved);
}

/* A page of a web server that lists files is gone through like a folder. */
static void a_folder_on_the_web_opens_in_the_network_window(void)
{
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwnd, hwndFirst = s_hwndFrame;
    WCHAR szPlace[128];
    int nPort = Listen(&s_hWeb, WebThread);

    CHECK(nPort != 0);
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"http://127.0.0.1:%d/music|Songs", nPort);
    WritePrivateProfileStringW(L"Network", L"1", szPlace, IniFile());
    s_hwndFrame = StartSecond(L"/network", &pi, &hwndFocus);
    s_pi = pi;

    /* Folders first; the links that are neither file nor folder are not there. */
    Key(VK_END);
    Key(VK_UP);
    CHECK_STR(NetworkLine(), L"Songs");
    Key(VK_RETURN);
    CHECK(WaitForNetworkLine(L"other"));
    CHECK(SendMessageW(GetDlgItem(s_hwndFrame, IDC_NET_LIST), LVM_GETITEMCOUNT, 0, 0) == 4);
    CHECK_STR(TextOf(s_hwndFrame), L"Songs - Network");
    Key(VK_END);
    CHECK_STR(NetworkLine(), L"a song.mp3");

    /* In and out again: the line is on the folder one came from. */
    Key(VK_HOME);
    Key(VK_RETURN);
    CHECK(WaitForNetworkLine(L"b.txt"));
    CHECK_STR(TextOf(s_hwndFrame), L"other - Network");
    PostMessageW(s_hwndFrame, WM_COMMAND, IDC_NET_SAVE, 0);
    CheckSaved(L"b.txt is saved.", 5);
    Key(VK_BACK);
    CHECK(WaitForNetworkLine(L"other"));

    /* A page that is no list is told, and nothing is lost. */
    Key(VK_DOWN);
    CHECK_STR(NetworkLine(), L"plain");
    Key(VK_RETURN);
    hwnd = WaitForNetworkQuestion();
    CHECK(hwnd != NULL);
    PostMessageW(hwnd, WM_COMMAND, IDCANCEL, 0);
    WaitUntilGone(hwnd);
    CHECK(WaitForNetworkLine(L"plain"));
    CHECK_STR(TextOf(s_hwndFrame), L"Songs - Network");

    /* Who will not say who they are stays outside; a wrong password is asked for again. */
    Key(VK_DOWN);
    CHECK_STR(NetworkLine(), L"secret");
    Key(VK_RETURN);
    AnswerWho(NULL);
    CHECK(WaitForNetworkLine(L"secret"));
    Key(VK_RETURN);
    AnswerWho(L"wrong");
    AnswerWho(L"bar");
    CHECK(WaitForNetworkLine(L"c.txt"));

    /* It is known now. Backspace from where the place begins leads back to the places. */
    Key(VK_BACK);
    CHECK(WaitForNetworkLine(L"secret"));
    Key(VK_RETURN);
    CHECK(WaitForNetworkLine(L"c.txt"));
    Key(VK_BACK);
    CHECK(WaitForNetworkLine(L"secret"));
    Key(VK_BACK);
    CHECK(WaitForNetworkLine(L"Songs"));

    WritePrivateProfileStringW(L"Network", NULL, NULL, IniFile());
    PostMessageW(s_hwndFrame, WM_COMMAND, IDCANCEL, 0);
    CHECK(WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    s_hwndFrame = hwndFirst;
    s_pi = piFirst;
    closesocket(s_hWeb);
}

/* ---- A server that takes its time ---- */

static SOCKET s_hSlow = INVALID_SOCKET;
static HANDLE s_hAsked, s_hGoOn;
static volatile LONG s_fSlow, s_fOtherPassword;

/* It wants foo and never, and with s_fSlow says so only after s_hGoOn. */
static DWORD WINAPI SlowThread(void *pv)
{
    static const char szPage[] = "<title>Index of /slow</title><a href=\"d.txt\">d.txt</a>\n";
    char szAsk[4096], szAnswer[1024];
    SOCKET h;
    int cb, cbMore;
    BOOL fMay;

    (void)pv;
    while ((h = accept(s_hSlow, NULL, NULL)) != INVALID_SOCKET)
    {
        for (cb = 0, szAsk[0] = '\0'; cb < (int)sizeof(szAsk) - 1 && strstr(szAsk, "\r\n\r\n") == NULL; cb += cbMore)
        {
            cbMore = recv(h, szAsk + cb, sizeof(szAsk) - 1 - cb, 0);
            if (cbMore <= 0)
                break;
            szAsk[cb + cbMore] = '\0';
        }
        fMay = strstr(szAsk, "Basic Zm9vOm5ldmVy") != NULL;
        if (strstr(szAsk, "Basic Zm9vOmJhcg==") != NULL)
            InterlockedExchange(&s_fOtherPassword, TRUE);
        if (s_fSlow && !fMay)
        {
            SetEvent(s_hAsked);
            WaitForSingleObject(s_hGoOn, 2 * WAIT_MS);
        }
        snprintf(szAnswer, sizeof(szAnswer), "HTTP/1.1 %s\r\nContent-Type: text/html\r\nContent-Length: %d\r\n"
            "Connection: close\r\n\r\n%s", fMay ? "200 OK" : "401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"Slow\"",
            fMay ? (int)strlen(szPage) : 0, fMay ? szPage : "");
        send(h, szAnswer, (int)strlen(szAnswer), 0);
        shutdown(h, SD_SEND);
        while (recv(h, szAsk, sizeof(szAsk), 0) > 0)
            ;
        closesocket(h);
    }
    return 0;
}

/* The user has gone on to another server and signed in there. What the first one says now must not get that password. */
static void a_password_goes_only_to_its_own_server(void)
{
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwndFirst = s_hwndFrame;
    WCHAR szPlace[128];
    int nSlow = Listen(&s_hSlow, SlowThread);
    int nPort = Listen(&s_hWeb, WebThread);

    CHECK(nSlow != 0 && nPort != 0);
    s_hAsked = CreateEventW(NULL, FALSE, FALSE, NULL);
    s_hGoOn = CreateEventW(NULL, TRUE, FALSE, NULL);
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"http://127.0.0.1:%d/slow/|First", nSlow);
    WritePrivateProfileStringW(L"Network", L"1", szPlace, IniFile());
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"http://127.0.0.1:%d/music/secret/|Second", nPort);
    WritePrivateProfileStringW(L"Network", L"2", szPlace, IniFile());
    s_hwndFrame = StartSecond(L"/network", &pi, &hwndFocus);
    s_pi = pi;

    Key(VK_END);
    Key(VK_UP);
    Key(VK_UP);
    CHECK_STR(NetworkLine(), L"First");
    Key(VK_RETURN);
    AnswerWho(L"never");
    CHECK(WaitForNetworkLine(L"d.txt"));

    InterlockedExchange(&s_fSlow, TRUE);
    Key(VK_F5);
    CHECK(WaitForSingleObject(s_hAsked, WAIT_MS) == WAIT_OBJECT_0);
    Key(VK_BACK);
    CHECK(WaitForNetworkLine(L"First"));
    Key(VK_DOWN);
    CHECK_STR(NetworkLine(), L"Second");
    Key(VK_RETURN);
    AnswerWho(L"bar");
    CHECK(WaitForNetworkLine(L"c.txt"));

    SetEvent(s_hGoOn);
    Sleep(1500);
    CHECK(!s_fOtherPassword);
    CHECK_STR(NetworkLine(), L"c.txt");

    /* And a message from nobody frees nothing. */
    PostMessageW(s_hwndFrame, WM_APP + 4, 1, 0x1234560);
    PostMessageW(s_hwndFrame, WM_APP + 1, 1, 0x1234560);
    Sleep(200);
    CHECK_STR(NetworkLine(), L"c.txt");

    WritePrivateProfileStringW(L"Network", NULL, NULL, IniFile());
    PostMessageW(s_hwndFrame, WM_COMMAND, IDCANCEL, 0);
    CHECK(WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    s_hwndFrame = hwndFirst;
    s_pi = piFirst;
    closesocket(s_hWeb);
    closesocket(s_hSlow);
}

/* WebDAV: a server without a page for its folder tells it all the same. Behind a password, Enter saves a file. */
static void a_webdav_folder_opens_in_the_network_window(void)
{
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwndFirst = s_hwndFrame;
    WCHAR szPlace[128];
    int nPort = Listen(&s_hWeb, WebThread);

    CHECK(nPort != 0);
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"http://127.0.0.1:%d/secretdav/|Cloud", nPort);
    WritePrivateProfileStringW(L"Network", L"1", szPlace, IniFile());
    s_hwndFrame = StartSecond(L"/network", &pi, &hwndFocus);
    s_pi = pi;

    Key(VK_END);
    Key(VK_UP);
    CHECK_STR(NetworkLine(), L"Cloud");
    Key(VK_RETURN);
    AnswerWho(L"bar");
    CHECK(WaitForNetworkLine(L"caf\x00e9"));
    CHECK(SendMessageW(GetDlgItem(s_hwndFrame, IDC_NET_LIST), LVM_GETITEMCOUNT, 0, 0) == 2);

    /* The empty folder in it, and back. */
    Key(VK_RETURN);
    CHECK(WaitForNetworkLine(L"This folder is empty."));
    Key(VK_BACK);
    CHECK(WaitForNetworkLine(L"caf\x00e9"));

    Key(VK_END);
    CHECK_STR(NetworkLine(), L"a & b.txt");
    Key(VK_RETURN);
    CheckSaved(L"a & b.txt is saved.", 5);
    CHECK_STR(NetworkLine(), L"a & b.txt");

    WritePrivateProfileStringW(L"Network", NULL, NULL, IniFile());
    PostMessageW(s_hwndFrame, WM_COMMAND, IDCANCEL, 0);
    CHECK(WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    s_hwndFrame = hwndFirst;
    s_pi = piFirst;
    closesocket(s_hWeb);
}

/* ---- An FTP server: "pub" is for everyone, and foo with the password bar has a file of their own ---- */

#define FTP_FILE_CB     300000

static SOCKET s_hFtp = INVALID_SOCKET;

/* What has been put there, by foo only: one file, and one more that is still to get its name. */
#define FTP_ROOM        400000
typedef struct { char szName[256]; volatile LONG cb; } FTPFILE;
static FTPFILE s_ftpPut, s_ftpPart;

/* What comes in folders goes here only, one line for each. */
static char s_szFtpLog[1024];
static volatile LONG s_cFtpVisits;

/* A folder with a file, one more folder with a file, and an empty one. */
#define FOLDER_PARTS(make, put) make "my songs\n" make "my songs/deep \xc3\xa9\n" put "my songs/deep \xc3\xa9/two.txt 20\n" \
    put "my songs/one.txt 10\n" make "my songs/void\n"

static void FtpSay(SOCKET h, const char *pszFormat, int n1, int n2)
{
    char sz[256];

    snprintf(sz, sizeof(sz), pszFormat, n1, n2);
    send(h, sz, (int)strlen(sz), 0);
}

static BOOL FtpHasMade(const char *pszFolder)
{
    char sz[300];

    snprintf(sz, sizeof(sz), "MKD %s\n", pszFolder);
    return strstr(s_szFtpLog, sz) != NULL;
}

/* What a folder has in it, as "ls -l" writes it. NULL: it is not shown. */
static const char *FtpList(const char *pszFolder, BOOL fFoo)
{
    if (strcmp(pszFolder, "pub/hidden") == 0)
        return NULL;
    if (strcmp(pszFolder, "pub") == 0)
        return "-rw-r--r-- 1 0 0 300000 Dec 06 2025 a b.bin\r\n"
            "drwxr-xr-x 1 0 0 4096 Dec 06 2025 hidden\r\n"
            "drwxr-xr-x 1 0 0 4096 Dec 06 2025 caf\xc3\xa9\r\n";
    if (strcmp(pszFolder, "pub/caf\xc3\xa9") == 0)
        return "-rw-r--r-- 1 0 0 12 Dec 06 2025 menu.txt\r\n";
    if (!fFoo)
        return "";
    if (s_ftpPut.szName[0] != '\0')
    {
        static char s_szList[512];

        snprintf(s_szList, sizeof(s_szList), "-rw-r--r-- 1 0 0 12 Dec 06 2025 mine.txt\r\n"
            "-rw-r--r-- 1 0 0 %ld Dec 06 2025 %s\r\n%s", (long)s_ftpPut.cb, s_ftpPut.szName,
            FtpHasMade("my songs") ? "drwxr-xr-x 1 0 0 4096 Dec 06 2025 my songs\r\n" : "");
        return s_szList;
    }
    return "-rw-r--r-- 1 0 0 12 Dec 06 2025 mine.txt\r\n";
}

/* The same in the form for programs, which not every server has: here for one folder only. */
static const char c_szFtpFacts[] =
    "type=cdir;modify=20251206120000; .\r\n"
    "Type=file;Size=300000;Modify=20251206120000; a b.bin\r\n"
    "Type=dir;Modify=20251206120000; hidden\r\n"
    "Type=dir;Modify=20251206120000; caf\xc3\xa9\r\n";

static BOOL FtpIsFolder(const char *psz)
{
    return strcmp(psz, "pub") == 0 || strcmp(psz, "pub/hidden") == 0 || strcmp(psz, "pub/caf\xc3\xa9") == 0;
}

static void FtpSend(SOCKET h, SOCKET hData, const char *pb, int cb)
{
    SOCKET hTo = accept(hData, NULL, NULL);

    FtpSay(h, "150 Here it comes\r\n", 0, 0);
    send(hTo, pb, cb, 0);
    shutdown(hTo, SD_SEND);
    closesocket(hTo);
    FtpSay(h, "226 Done\r\n", 0, 0);
}

static FTPFILE *FtpFind(const char *pszName)
{
    return strcmp(pszName, s_ftpPut.szName) == 0 ? &s_ftpPut : strcmp(pszName, s_ftpPart.szName) == 0 ? &s_ftpPart : NULL;
}

static void FtpTake(SOCKET h, SOCKET hData, const char *pszName)
{
    static char s_ab[4096];
    FTPFILE *pf = strstr(pszName, ".part") != NULL ? &s_ftpPart : &s_ftpPut;
    SOCKET hFrom;
    LONG cbAll = 0;
    int cb;

    FtpSay(h, "150 Send it\r\n", 0, 0);
    hFrom = accept(hData, NULL, NULL);
    while ((cb = recv(hFrom, s_ab, sizeof(s_ab), 0)) > 0)
        cbAll += cb;
    closesocket(hFrom);
    if (strchr(pszName, '/') != NULL)
    {
        cb = (int)strlen(s_szFtpLog);
        snprintf(s_szFtpLog + cb, sizeof(s_szFtpLog) - cb, "STOR %s %ld\n", pszName, (long)cbAll);
        FtpSay(h, "226 Done\r\n", 0, 0);
        return;
    }
    lstrcpynA(pf->szName, pszName, sizeof(pf->szName));
    pf->cb = min(cbAll, FTP_ROOM);
    FtpSay(h, cbAll > FTP_ROOM ? "552 No room\r\n" : "226 Done\r\n", 0, 0);
}

static DWORD WINAPI FtpTalk(void *pv)
{
    static char s_abFile[FTP_FILE_CB];
    SOCKET h = (SOCKET)(ULONG_PTR)pv, hData = INVALID_SOCKET;
    struct sockaddr_in sa;
    char sz[512], szFolder[256] = "", *pszName;
    BOOL fFoo = FALSE;
    int cb, cbAddress;

    InterlockedIncrement(&s_cFtpVisits);
    FtpSay(h, "220 Hello\r\n", 0, 0);
    for (;;)
    {
        for (cb = 0; cb < (int)sizeof(sz) - 1 && recv(h, sz + cb, 1, 0) == 1 && sz[cb] != '\n'; cb++)
            ;
        sz[cb] = '\0';
        if (cb == 0)
            break;
        if (sz[cb - 1] == '\r')
            sz[cb - 1] = '\0';
        pszName = strchr(sz, ' ') != NULL ? strchr(sz, ' ') + 1 : sz + strlen(sz);

        if (strncmp(sz, "USER ", 5) == 0)
        {
            fFoo = strcmp(pszName, "foo") == 0;
            FtpSay(h, "331 And the password?\r\n", 0, 0);
        }
        else if (strncmp(sz, "PASS ", 5) == 0)
            FtpSay(h, !fFoo || strcmp(pszName, "bar") == 0 ? "230 Come in\r\n" : "530 No\r\n", 0, 0);
        else if (strncmp(sz, "CWD ", 4) == 0 && FtpIsFolder(pszName))
        {
            lstrcpynA(szFolder, pszName, sizeof(szFolder));
            FtpSay(h, "250 Yes\r\n", 0, 0);
        }
        else if (strcmp(sz, "PWD") == 0)
            FtpSay(h, "257 \"/\" is where you are\r\n", 0, 0);
        else if (strncmp(sz, "CWD ", 4) == 0 && (strcmp(pszName, "/") == 0 || FtpHasMade(pszName)))
            FtpSay(h, "250 Yes\r\n", 0, 0);
        else if (strncmp(sz, "MKD ", 4) == 0 && fFoo && !FtpHasMade(pszName))
        {
            cb = (int)strlen(s_szFtpLog);
            snprintf(s_szFtpLog + cb, sizeof(s_szFtpLog) - cb, "%s\n", sz);
            FtpSay(h, "257 Made\r\n", 0, 0);
        }
        else if (strcmp(sz, "PASV") == 0)
        {
            ZeroMemory(&sa, sizeof(sa));
            sa.sin_family = AF_INET;
            sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            cbAddress = sizeof(sa);
            if (hData != INVALID_SOCKET)
                closesocket(hData);
            hData = socket(AF_INET, SOCK_STREAM, 0);
            bind(hData, (struct sockaddr *)&sa, sizeof(sa));
            listen(hData, 1);
            getsockname(hData, (struct sockaddr *)&sa, &cbAddress);
            FtpSay(h, "227 Here (127,0,0,1,%d,%d)\r\n", ntohs(sa.sin_port) >> 8, ntohs(sa.sin_port) & 255);
        }
        else if (strcmp(sz, "MLSD") == 0 && strcmp(szFolder, "pub") == 0)
            FtpSend(h, hData, c_szFtpFacts, (int)strlen(c_szFtpFacts));
        else if (strncmp(sz, "LIST", 4) == 0 && FtpList(szFolder, fFoo) != NULL)
            FtpSend(h, hData, FtpList(szFolder, fFoo), (int)strlen(FtpList(szFolder, fFoo)));
        else if (strncmp(sz, "SIZE ", 5) == 0 && (strcmp(pszName, "pub/a b.bin") == 0 ||
            strcmp(pszName, "pub/hidden/known.bin") == 0))
            FtpSay(h, "213 %d\r\n", FTP_FILE_CB, 0);
        else if (strncmp(sz, "TYPE ", 5) == 0 || strncmp(sz, "RNFR ", 5) == 0)
            FtpSay(h, sz[0] == 'T' ? "200 Yes\r\n" : "350 And to?\r\n", 0, 0);
        else if (strncmp(sz, "RNTO ", 5) == 0 && s_ftpPut.szName[0] == '\0')     /* only to a name that is free */
        {
            lstrcpynA(s_ftpPut.szName, pszName, sizeof(s_ftpPut.szName));
            s_ftpPut.cb = s_ftpPart.cb;
            s_ftpPart.szName[0] = '\0';
            FtpSay(h, "250 Yes\r\n", 0, 0);
        }
        else if (strncmp(sz, "SIZE ", 5) == 0 && FtpFind(pszName) != NULL)
            FtpSay(h, "213 %d\r\n", (int)FtpFind(pszName)->cb, 0);
        else if (strncmp(sz, "STOR ", 5) == 0 && fFoo)
            FtpTake(h, hData, pszName);
        else if (strncmp(sz, "DELE ", 5) == 0 && fFoo && FtpFind(pszName) != NULL)
        {
            FtpFind(pszName)->szName[0] = '\0';
            FtpSay(h, "250 Gone\r\n", 0, 0);
        }
        else if (strcmp(sz, "RETR pub/caf\xc3\xa9/menu.txt") == 0)
            FtpSend(h, hData, "soup, bread\n", 12);
        else if (strcmp(sz, "RETR pub/a b.bin") == 0)
        {
            memset(s_abFile, 'x', sizeof(s_abFile));
            FtpSend(h, hData, s_abFile, sizeof(s_abFile));
        }
        else if (strcmp(sz, "QUIT") == 0)
            break;
        else
            FtpSay(h, "550 Permission denied\r\n", 0, 0);
    }
    if (hData != INVALID_SOCKET)
        closesocket(hData);
    closesocket(h);
    return 0;
}

static DWORD WINAPI FtpThread(void *pv)
{
    SOCKET h;

    (void)pv;
    while ((h = accept(s_hFtp, NULL, NULL)) != INVALID_SOCKET)
        CloseHandle(CreateThread(NULL, 0, FtpTalk, (void *)(ULONG_PTR)h, 0, NULL));
    return 0;
}

static void MakeSized(const WCHAR *pszPath, DWORD cb)
{
    HANDLE hFile = CreateFileW(pszPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

    SetFilePointer(hFile, (LONG)cb, NULL, FILE_BEGIN);
    CHECK(SetEndOfFile(hFile));
    CloseHandle(hFile);
}

/* A message or a question, and not the window that shows how far it is. */
static BOOL AnswerBox(int idButton)
{
    DWORD dwStart = GetTickCount();
    HWND hwnd;

    while (((hwnd = GetLastActivePopup(s_hwndFrame)) == s_hwndFrame || !IsWindowVisible(hwnd) ||
        lstrcmpW(TextOf(hwnd), L"Network") != 0) && GetTickCount() - dwStart < WAIT_MS)
        Sleep(50);
    if (hwnd == s_hwndFrame || lstrcmpW(TextOf(hwnd), L"Network") != 0)
        return FALSE;
    Sleep(200);
    PostMessageW(hwnd, WM_COMMAND, (WPARAM)idButton, 0);
    WaitUntilGone(hwnd);
    return TRUE;
}

static void ChooseUpload(const WCHAR *pszPath)
{
    HWND hwnd;

    CHECK(IsWindowEnabled(GetDlgItem(s_hwndFrame, IDC_NET_UPLOAD)));
    PostMessageW(s_hwndFrame, WM_COMMAND, IDC_NET_UPLOAD, 0);
    hwnd = WaitForNetworkQuestion();
    CHECK(hwnd != NULL);
    if (hwnd == NULL)
        return;
    EnumChildWindows(hwnd, FillInName, (LPARAM)pszPath);
    PostMessageW(hwnd, WM_COMMAND, IDOK, 0);
    WaitUntilGone(hwnd);
}

/* The tests of other builds may run beside these, and there is one clipboard for all. It is for a moment only, from the
   copying to the pasting: whoever waits too long goes on without it, and takes what is there from the others. */
static HANDLE TakeClipboard(void)
{
    HANDLE hMutex = CreateMutexW(NULL, FALSE, L"winfile-tests-clipboard");

    CHECK(WaitForSingleObject(hMutex, 60000) != WAIT_TIMEOUT);
    return hMutex;
}

static void GiveClipboard(HANDLE hMutex)
{
    ReleaseMutex(hMutex);
    CloseHandle(hMutex);
}

/* Copied as every program does it, and pasted with the key. */
static void PasteUpload(const WCHAR *pszPath)
{
    SIZE_T cb = sizeof(DROPFILES) + (lstrlenW(pszPath) + 2) * sizeof(WCHAR);
    HGLOBAL hMem = GlobalAlloc(GHND, cb);
    DROPFILES *pdf = GlobalLock(hMem);
    HANDLE hMutex = TakeClipboard();
    BOOL fOpen;
    int i;

    pdf->pFiles = sizeof(DROPFILES);
    pdf->fWide = TRUE;
    lstrcpyW((WCHAR *)(pdf + 1), pszPath);
    GlobalUnlock(hMem);

    /* Another program, such as one that watches the clipboard, may have it open for a moment. */
    for (i = 0, fOpen = OpenClipboard(NULL); !fOpen && i < 50; i++)
    {
        Sleep(20);
        fOpen = OpenClipboard(NULL);
    }
    CHECK(fOpen);
    EmptyClipboard();
    CHECK(SetClipboardData(CF_HDROP, hMem) != NULL);
    CloseClipboard();
    CtrlKey('V');               /* which comes back when it has been pasted */
    GiveClipboard(hMutex);
}

static BOOL HasServerFile(void)
{
    return IsClipboardFormatAvailable(RegisterClipboardFormatW(L"PMShell file on a server"));
}

/* Ctrl+C in the Network window. Another program, such as the one that shares the clipboard of a virtual machine with its
   host, may have it open just then, or put something else there. */
static void CopyOnServer(void)
{
    int i;

    for (i = 0; i < 20; i++)
    {
        CtrlKey('C');
        Sleep(100);
        if (HasServerFile())
            return;
    }
    CHECK(HasServerFile());
}

/* The file on the server that the keyboard is on comes over when it is pasted into a folder in File Manager. */
static void CheckCopyToFileManager(const WCHAR *pszName, DWORD cb)
{
    PROCESS_INFORMATION pi, piNetwork = s_pi;
    HWND hwndFocus, hwndNetwork = s_hwndFrame;
    WCHAR szFolder[MAX_PATH + 2], szPath[MAX_PATH];
    HANDLE hMutex = TakeClipboard();
    DWORD dwStart;

    PathCombineW(szPath, InRoot(L"files\\Beta"), pszName);
    wnsprintfW(szFolder, ARRAYSIZE(szFolder), L"\"%s\"", InRoot(L"files\\Beta"));
    CopyOnServer();
    s_hwndFrame = StartSecond(szFolder, &pi, &hwndFocus);
    s_pi = pi;
    CHECK(HasServerFile());
    CtrlKey('V');
    for (dwStart = GetTickCount(); SizeOfFile(szPath) != cb && GetTickCount() - dwStart < WAIT_MS; )
        Sleep(50);
    CHECK(SizeOfFile(szPath) == cb);
    GiveClipboard(hMutex);
    Settle();
    StopSecond(s_hwndFrame, &pi);
    DeleteFileW(szPath);
    s_hwndFrame = hwndNetwork;
    s_pi = piNetwork;
}

static void MakeSongs(WCHAR *pszFolder)
{
    WCHAR sz[MAX_PATH];

    PathCombineW(pszFolder, s_szRoot, L"my songs");
    CreateDirectoryW(pszFolder, NULL);
    PathCombineW(sz, pszFolder, L"one.txt");
    MakeSized(sz, 10);
    PathCombineW(sz, pszFolder, L"void");
    CreateDirectoryW(sz, NULL);
    PathCombineW(sz, pszFolder, L"deep \x00e9");
    CreateDirectoryW(sz, NULL);
    PathAppendW(sz, L"two.txt");
    MakeSized(sz, 20);
}

static void DeleteSongs(const WCHAR *pszFolder)
{
    WCHAR sz[MAX_PATH];

    PathCombineW(sz, pszFolder, L"deep \x00e9\\two.txt");
    DeleteFileW(sz);
    PathRemoveFileSpecW(sz);
    RemoveDirectoryW(sz);
    PathCombineW(sz, pszFolder, L"void");
    RemoveDirectoryW(sz);
    PathCombineW(sz, pszFolder, L"one.txt");
    DeleteFileW(sz);
    CHECK(RemoveDirectoryW(pszFolder));
}

/* A whole folder of the server, on one line: in and out of each folder in it. One is not shown, and that is told. */
static void CheckFtpFolderToFileManager(int nPort)
{
    PROCESS_INFORMATION pi, piNetwork = s_pi;
    HWND hwndFocus, hwndNetwork = s_hwndFrame;
    WCHAR szFolder[MAX_PATH + 2], sz[MAX_PATH], *psz;
    HANDLE hMutex = TakeClipboard();
    HGLOBAL hMem = GlobalAlloc(GHND, 256 * sizeof(WCHAR));
    LONG cVisits = s_cFtpVisits;
    DWORD dwStart;

    psz = GlobalLock(hMem);
    wnsprintfW(psz, 200, L"ftp://127.0.0.1:%d/pub/", nPort);
    lstrcpyW(psz + lstrlenW(psz) + 1, L"pub");
    GlobalUnlock(hMem);
    for (dwStart = GetTickCount(); !OpenClipboard(NULL) && GetTickCount() - dwStart < WAIT_MS; )
        Sleep(20);
    EmptyClipboard();
    CHECK(SetClipboardData(RegisterClipboardFormatW(L"PMShell file on a server"), hMem) != NULL);
    CloseClipboard();
    wnsprintfW(szFolder, ARRAYSIZE(szFolder), L"\"%s\"", InRoot(L"files\\Beta"));
    s_hwndFrame = StartSecond(szFolder, &pi, &hwndFocus);
    s_pi = pi;
    CtrlKey('V');
    for (dwStart = GetTickCount(); GetTickCount() - dwStart < WAIT_MS &&
        lstrcmpW(TextOf(GetLastActivePopup(s_hwndFrame)), L"Network") != 0; )
        Sleep(50);
    CHECK(AnswerBox(IDCANCEL));
    GiveClipboard(hMutex);
    Settle();
    StopSecond(s_hwndFrame, &pi);
    s_hwndFrame = hwndNetwork;
    s_pi = piNetwork;
    CHECK(s_cFtpVisits - cVisits == 1);

    PathCombineW(sz, InRoot(L"files\\Beta"), L"pub\\caf\x00e9\\menu.txt");
    CHECK(SizeOfFile(sz) == 12);
    CHECK(DeleteFileW(sz));
    PathRemoveFileSpecW(sz);
    CHECK(RemoveDirectoryW(sz));
    PathRemoveFileSpecW(sz);
    PathAppendW(sz, L"a b.bin");
    CHECK(SizeOfFile(sz) == FTP_FILE_CB);
    CHECK(DeleteFileW(sz));
    PathRemoveFileSpecW(sz);
    PathAppendW(sz, L"hidden");
    CHECK(RemoveDirectoryW(sz));
    PathRemoveFileSpecW(sz);
    CHECK(RemoveDirectoryW(sz));
}

/* In the folder of foo, who may. A refusal and a server that is full are told, and nothing half is left there. */
static void CheckUploads(void)
{
    WCHAR szPath[MAX_PATH], szFolder[MAX_PATH];
    LONG cVisits;
    DWORD dwStart;

    s_ftpPut.szName[0] = s_ftpPart.szName[0] = '\0';
    PathCombineW(szPath, s_szRoot, L"new \x00fc.bin");
    MakeSized(szPath, 200000);
    PasteUpload(szPath);
    CHECK(WaitForNetworkLine(L"new \x00fc.bin"));
    CHECK(strcmp(s_ftpPut.szName, "new \xc3\xbc.bin") == 0);
    CHECK(s_ftpPut.cb == 200000);

    /* A whole folder, on one line with the server; then the list is read. Once more, into the one that is there. */
    MakeSongs(szFolder);
    s_szFtpLog[0] = '\0';
    cVisits = s_cFtpVisits;
    PasteUpload(szFolder);
    CHECK(WaitForNetworkLine(L"my songs"));
    CHECK(strcmp(s_szFtpLog, FOLDER_PARTS("MKD ", "STOR ")) == 0);
    CHECK(s_cFtpVisits - cVisits == 2);
    PasteUpload(szFolder);
    CHECK(AnswerBox(IDYES));
    for (dwStart = GetTickCount(); s_cFtpVisits - cVisits < 4 && GetTickCount() - dwStart < WAIT_MS; )
        Sleep(50);
    CHECK(WaitForNetworkLine(L"my songs"));
    CHECK(strstr(strstr(s_szFtpLog, "my songs/void\n"), "STOR my songs/one.txt 10\n") != NULL);
    s_szFtpLog[0] = '\0';
    DeleteSongs(szFolder);

    /* It is there now. No leaves it as it is, and Yes puts the other one there. */
    MakeSized(szPath, 70000);
    ChooseUpload(szPath);
    CHECK(AnswerBox(IDNO));
    CHECK(s_ftpPut.cb == 200000);
    ChooseUpload(szPath);
    CHECK(AnswerBox(IDYES));
    for (dwStart = GetTickCount(); s_ftpPut.cb != 70000 && GetTickCount() - dwStart < WAIT_MS; )
        Sleep(50);
    Sleep(1000);        /* the list is read again */
    CHECK(WaitForNetworkLine(L"new \x00fc.bin"));
    CHECK(s_ftpPut.cb == 70000);
    CHECK(s_ftpPart.szName[0] == '\0');

    /* One that finds no room does not take the old one with it. */
    MakeSized(szPath, FTP_ROOM + 100000);
    ChooseUpload(szPath);
    CHECK(AnswerBox(IDYES));
    CHECK(AnswerBox(IDCANCEL));
    CHECK(strcmp(s_ftpPut.szName, "new \xc3\xbc.bin") == 0);
    CHECK(s_ftpPut.cb == 70000);
    CHECK(s_ftpPart.szName[0] == '\0');
    CHECK_STR(NetworkLine(), L"new \x00fc.bin");
    DeleteFileW(szPath);

    /* A new one leaves nothing there. */
    s_ftpPut.szName[0] = '\0';

    PathCombineW(szPath, s_szRoot, L"big.bin");
    MakeSized(szPath, FTP_ROOM + 1);
    ChooseUpload(szPath);
    CHECK(AnswerBox(IDCANCEL));
    CHECK(s_ftpPut.szName[0] == '\0');
    CHECK_STR(NetworkLine(), L"new \x00fc.bin");
    DeleteFileW(szPath);
}

static void PressF10(void)
{
    PostMessageW(FocusWindow(), WM_SYSKEYDOWN, VK_F10, 0x00440001);
    Sleep(300);         /* Shift is held down until the menu is there */
}

/* The Applications key, with what fits to a file that no other program can open by itself. */
static void CheckMenuOfLine(void)
{
    static const UINT c_auThere[] = { IDC_NET_VIEW, IDC_NET_VIEWWITH, IDC_NET_SAVE, IDC_NET_COPY, IDC_NET_REFRESH };
    static const UINT c_auNot[] = { IDOK, IDC_NET_RENAME, IDC_NET_REMOVE, IDC_NET_DRIVE };
    HWND hwndList = GetDlgItem(s_hwndFrame, IDC_NET_LIST);
    BOOL fLineBefore = TRUE;
    HMENU hMenu;
    int i;

    PostMessageW(hwndList, WM_KEYDOWN, VK_APPS, 0x015D0001);
    PostMessageW(hwndList, WM_KEYUP, VK_APPS, (LPARAM)0xC15D0001);
    hMenu = MenuOf(FindMenu(NULL));
    CHECK(hMenu != NULL);
    for (i = 0; i < (int)ARRAYSIZE(c_auThere); i++)
        CHECK(GetMenuState(hMenu, c_auThere[i], MF_BYCOMMAND) == 0);
    for (i = 0; i < (int)ARRAYSIZE(c_auNot); i++)
        CHECK(GetMenuState(hMenu, c_auNot[i], MF_BYCOMMAND) == (UINT)-1);
    for (i = 0; i < GetMenuItemCount(hMenu); i++)
    {
        BOOL fLine = (GetMenuState(hMenu, (UINT)i, MF_BYPOSITION) & MF_SEPARATOR) != 0;

        CHECK(!fLine || !fLineBefore);
        fLineBefore = fLine;
    }
    CHECK(!fLineBefore);
    CloseMenus();
    CHECK_STR(NetworkLine(), L"a b.bin");

    /* And Shift+F10, which opened the menu of the window itself. */
    WithShift(PressF10);
    hMenu = MenuOf(FindMenu(NULL));
    CHECK(hMenu != NULL && GetMenuState(hMenu, IDC_NET_VIEWWITH, MF_BYCOMMAND) == 0);
    CloseMenus();
    CHECK_STR(NetworkLine(), L"a b.bin");
}

/* An FTP server is gone through like a folder, a file of it can be saved, and others put there. */
static void an_ftp_server_opens_and_its_files_can_be_saved(void)
{
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwnd, hwndFirst = s_hwndFrame;
    WCHAR szPlace[MAX_PATH];
    int nPort = Listen(&s_hFtp, FtpThread);

    CHECK(nPort != 0);
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"ftp://127.0.0.1:%d/pub|Files", nPort);
    WritePrivateProfileStringW(L"Network", L"1", szPlace, IniFile());
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"ftp://foo:never@127.0.0.1:%d/|Mine", nPort);
    WritePrivateProfileStringW(L"Network", L"2", szPlace, IniFile());
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"ftp://127.0.0.1:%d/pub/hidden/known.bin|Known", nPort);
    WritePrivateProfileStringW(L"Network", L"3", szPlace, IniFile());
    s_hwndFrame = StartSecond(L"/network", &pi, &hwndFocus);
    s_pi = pi;

    /* The address of a file shows that file, even where the server shows no list. */
    Key(VK_END);
    Key(VK_UP);
    CHECK_STR(NetworkLine(), L"Known");
    Key(VK_RETURN);
    CHECK(WaitForNetworkLine(L"known.bin"));
    Key(VK_BACK);
    CHECK(WaitForNetworkLine(L"Known"));

    /* With a name in the address it asks at once, and again after a wrong password. */
    Key(VK_UP);
    CHECK_STR(NetworkLine(), L"Mine");
    Key(VK_RETURN);
    AnswerWho(L"wrong");
    AnswerWho(L"bar");
    CHECK(WaitForNetworkLine(L"mine.txt"));
    CheckUploads();
    Key(VK_BACK);
    CHECK(WaitForNetworkLine(L"Mine"));
    CHECK(!IsWindowEnabled(GetDlgItem(s_hwndFrame, IDC_NET_UPLOAD)));

    /* Everyone may see this one. */
    Key(VK_UP);
    CHECK_STR(NetworkLine(), L"Files");
    Key(VK_RETURN);
    CHECK(WaitForNetworkLine(L"caf\x00e9"));
    Key(VK_RETURN);
    CHECK(WaitForNetworkLine(L"menu.txt"));
    PathCombineW(szPlace, s_szRoot, L"no.bin");
    MakeSized(szPlace, 10);
    ChooseUpload(szPlace);
    CHECK(AnswerBox(IDCANCEL));
    DeleteFileW(szPlace);
    CHECK_STR(NetworkLine(), L"menu.txt");
    Key(VK_BACK);
    CHECK(WaitForNetworkLine(L"caf\x00e9"));

    /* A folder that is not shown is not called empty. */
    Key(VK_DOWN);
    CHECK_STR(NetworkLine(), L"hidden");
    Key(VK_RETURN);
    hwnd = WaitForNetworkQuestion();
    CHECK(hwnd != NULL);
    PostMessageW(hwnd, WM_COMMAND, IDCANCEL, 0);
    WaitUntilGone(hwnd);
    CHECK(WaitForNetworkLine(L"hidden"));

    /* Enter saves a file: nothing else can open it from there. */
    Key(VK_END);
    CHECK_STR(NetworkLine(), L"a b.bin");
    CheckMenuOfLine();
    Key(VK_RETURN);
    CheckSaved(L"a b.bin is saved.", FTP_FILE_CB);
    CHECK_STR(NetworkLine(), L"a b.bin");
    CheckCopyToFileManager(L"a b.bin", FTP_FILE_CB);
    CheckFtpFolderToFileManager(nPort);

    WritePrivateProfileStringW(L"Network", NULL, NULL, IniFile());
    PostMessageW(s_hwndFrame, WM_COMMAND, IDCANCEL, 0);
    CHECK(WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    s_hwndFrame = hwndFirst;
    s_pi = piFirst;
    closesocket(s_hFtp);
}

/* A whole folder comes as well. What a server calls its files never leads out of the folder, and what it does not give
   out is told. */
static void CheckFolderToFileManager(void)
{
    PROCESS_INFORMATION pi, piNetwork = s_pi;
    HWND hwndFocus, hwndNetwork = s_hwndFrame;
    WCHAR szFolder[MAX_PATH + 2], szNew[MAX_PATH], sz[MAX_PATH];
    HANDLE hMutex = TakeClipboard();
    DWORD dwStart;

    wnsprintfW(szFolder, ARRAYSIZE(szFolder), L"\"%s\"", InRoot(L"files\\Beta"));
    CopyOnServer();
    s_hwndFrame = StartSecond(szFolder, &pi, &hwndFocus);
    s_pi = pi;
    CHECK(HasServerFile());
    CtrlKey('V');
    /* Another program, which has not been told the password. */
    for (dwStart = GetTickCount(); GetTickCount() - dwStart < WAIT_MS &&
        StrStrW(TextOf(GetLastActivePopup(s_hwndFrame)), L"Sign in") == NULL; )
        Sleep(50);
    AnswerWho(L"bar");
    for (dwStart = GetTickCount(); GetTickCount() - dwStart < WAIT_MS &&
        lstrcmpW(TextOf(GetLastActivePopup(s_hwndFrame)), L"Network") != 0; )
        Sleep(50);
    CHECK(AnswerBox(IDCANCEL));
    GiveClipboard(hMutex);
    Settle();
    StopSecond(s_hwndFrame, &pi);
    s_hwndFrame = hwndNetwork;
    s_pi = piNetwork;

    PathCombineW(szNew, InRoot(L"files\\Beta"), L"my songs");
    PathCombineW(sz, szNew, L".._.._evil.txt");
    CHECK(SizeOfFile(sz) == 3);
    CHECK(DeleteFileW(sz));
    PathCombineW(sz, szNew, L"_NUL");
    CHECK(SizeOfFile(sz) == 4);
    CHECK(DeleteFileW(sz));
    PathCombineW(sz, szNew, L"one.txt");
    CHECK(SizeOfFile(sz) == 10);
    PathCombineW(sz, szNew, L"deep \x00e9\\two.txt");
    CHECK(SizeOfFile(sz) == 20);
    PathCombineW(sz, szNew, L"void");
    CHECK(PathIsDirectoryW(sz));
    DeleteSongs(szNew);         /* which fails if there is anything else in it */
}

/* ---- A WebDAV server that keeps what it is given, for foo with the password bar ---- */

#define STORE_MAX       16
typedef struct { char szPath[200]; long cb; BOOL fFolder; } STORED;
static STORED s_aStored[STORE_MAX];
static char s_szStoreLog[2048];
static SOCKET s_hStore = INVALID_SOCKET;
static volatile LONG s_fStoreHolds;     /* a file that comes is left to wait */
static volatile LONG s_nStoreSlow;      /* it is taken slowly; 2: the server has had enough, once */

static STORED *StoreFind(const char *pszPath)
{
    int i;

    for (i = 0; i < STORE_MAX; i++)
        if (strcmp(s_aStored[i].szPath, pszPath) == 0)
            return &s_aStored[i];
    return NULL;
}

static const char *StoreDo(const char *pszAsk, const char *pszMethod, char *pszPath, long cb, char *pszBody, int cbBody)
{
    size_t cch = strlen(pszPath);
    STORED *ps;
    const char *psz;
    int i, n;

    if (cch != 0 && pszPath[cch - 1] == '/')
        pszPath[--cch] = '\0';
    ps = StoreFind(pszPath);
    if (strcmp(pszMethod, "GET") == 0)
    {
        if (ps == NULL || ps->fFolder || ps->cb < 0 || ps->cb >= cbBody)
            return "404 Not Found";
        memset(pszBody, 'x', ps->cb);
        pszBody[ps->cb] = '\0';
        return "200 OK";
    }
    if (strcmp(pszMethod, "PROPFIND") == 0)
    {
        BOOL fRoot = strcmp(pszPath, "/store") == 0;

        if (ps == NULL && !fRoot)
            return "404 Not Found";
        n = snprintf(pszBody, cbBody, "<multistatus xmlns=\"DAV:\">");
        for (i = -1; i < STORE_MAX; i++)
        {
            const STORED *pi = i < 0 ? ps : &s_aStored[i];

            if (i >= 0 && (strstr(pszAsk, "Depth: 1") == NULL || strncmp(pi->szPath, pszPath, cch) != 0 ||
                pi->szPath[cch] != '/' || strchr(pi->szPath + cch + 1, '/') != NULL))
                continue;
            n += snprintf(pszBody + n, cbBody - n, "<response><href>%s%s</href><propstat><prop><resourcetype>%s</resourcetype>"
                "</prop><status>HTTP/1.1 200 OK</status></propstat></response>", pi != NULL ? pi->szPath : pszPath,
                pi == NULL || pi->fFolder ? "/" : "", pi == NULL || pi->fFolder ? "<collection/>" : "");
        }
        snprintf(pszBody + n, cbBody - n, "</multistatus>");
        return "207 Multi-Status";
    }

    n = (int)strlen(s_szStoreLog);
    snprintf(s_szStoreLog + n, sizeof(s_szStoreLog) - n, "%s %s %ld\n", pszMethod, pszPath, cb);
    if (strcmp(pszMethod, "DELETE") == 0 && ps != NULL)
        ps->szPath[0] = '\0';
    else if (strcmp(pszMethod, "MOVE") == 0 && ps != NULL && (psz = strstr(pszAsk, "/store/")) != NULL &&
        (psz = strstr(strstr(pszAsk, "Destination: http://"), "/store/")) != NULL)
    {
        char szTo[200];

        lstrcpynA(szTo, psz, (int)min(sizeof(szTo), strcspn(psz, "\r") + 1));
        /* What was there goes first, with all that is in it. */
        for (i = 0; i < STORE_MAX; i++)
            if (strncmp(s_aStored[i].szPath, szTo, strlen(szTo)) == 0 && strchr("/", s_aStored[i].szPath[strlen(szTo)]))
                s_aStored[i].szPath[0] = '\0';
        lstrcpynA(ps->szPath, szTo, sizeof(ps->szPath));
    }
    else if (strcmp(pszMethod, "MKCOL") == 0 && ps != NULL)
        return "405 Method Not Allowed";
    else if (strcmp(pszMethod, "MKCOL") == 0 || strcmp(pszMethod, "PUT") == 0)
    {
        if (ps == NULL)
            ps = StoreFind("");
        lstrcpynA(ps->szPath, pszPath, sizeof(ps->szPath));
        ps->cb = cb;
        ps->fFolder = pszMethod[0] == 'M';
    }
    else
        return "404 Not Found";
    return "201 Created";
}

static DWORD WINAPI StoreThread(void *pv)
{
    static char s_szAsk[0x10000], s_szBody[0x4000], s_szAnswer[0x5000];
    SOCKET h;

    (void)pv;
    while ((h = accept(s_hStore, NULL, NULL)) != INVALID_SOCKET)
    {
        const char *pszHead = "401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"Store\"", *psz;
        char szMethod[16] = "", szPath[200] = "", *pszEnd = NULL;
        long cbAll = 0, cbCome;
        int cb = 0, cbMore;

        while (pszEnd == NULL && (cbMore = recv(h, s_szAsk + cb, sizeof(s_szAsk) - 1 - cb, 0)) > 0)
        {
            s_szAsk[cb += cbMore] = '\0';
            pszEnd = strstr(s_szAsk, "\r\n\r\n");
        }
        if (pszEnd != NULL)
        {
            cbCome = (long)(s_szAsk + cb - pszEnd - 4);
            pszEnd[2] = '\0';
            cb = (int)strcspn(s_szAsk, " ");
            lstrcpynA(szMethod, s_szAsk, min(cb + 1, (int)sizeof(szMethod)));
            lstrcpynA(szPath, s_szAsk + cb + 1, (int)min(strcspn(s_szAsk + cb + 1, " ") + 1, sizeof(szPath)));
            if ((psz = strstr(s_szAsk, "Content-Length: ")) != NULL)
                cbAll = atol(psz + 16);
            while (s_fStoreHolds && strcmp(szMethod, "PUT") == 0)
                Sleep(20);
            while (cbCome < cbAll && (cbMore = recv(h, s_szBody, (int)min(sizeof(s_szBody), (size_t)(cbAll - cbCome)), 0)) > 0)
            {
                cbCome += cbMore;
                if (s_nStoreSlow == 1)
                    Sleep(10);
                if (InterlockedCompareExchange(&s_nStoreSlow, 1, 2) == 2)
                    break;
            }
            if (cbCome < cbAll)
            {
                closesocket(h);
                continue;
            }
            s_szBody[0] = '\0';
            if (strstr(s_szAsk, "Basic Zm9vOmJhcg==") != NULL)
                pszHead = StoreDo(s_szAsk, szMethod, szPath, cbCome, s_szBody, sizeof(s_szBody));
            else if (strcmp(szMethod, "PUT") == 0)
                lstrcatA(s_szStoreLog, "WITHOUT A NAME\n");
            snprintf(s_szAnswer, sizeof(s_szAnswer), "HTTP/1.1 %s\r\nContent-Type: text/xml\r\nContent-Length: %d\r\n"
                "Connection: close\r\n\r\n%s", pszHead, (int)strlen(s_szBody), s_szBody);
            send(h, s_szAnswer, (int)strlen(s_szAnswer), 0);
            shutdown(h, SD_SEND);
            while (recv(h, s_szBody, sizeof(s_szBody), 0) > 0)
                ;
        }
        closesocket(h);
    }
    return 0;
}

static void files_and_folders_go_to_a_webdav_server(void)
{
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwndFirst = s_hwndFrame;
    WCHAR szPlace[128], szFile[MAX_PATH], szFolder[MAX_PATH];
    int nStore = Listen(&s_hStore, StoreThread), nPort = Listen(&s_hWeb, WebThread);
    const char *psz;
    char szPath[64];
    DWORD dwStart;

    CHECK(nStore != 0 && nPort != 0);
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"http://127.0.0.1:%d/music/|Songs", nPort);
    WritePrivateProfileStringW(L"Network", L"1", szPlace, IniFile());
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"http://127.0.0.1:%d/store/|Store", nStore);
    WritePrivateProfileStringW(L"Network", L"2", szPlace, IniFile());
    s_hwndFrame = StartSecond(L"/network", &pi, &hwndFocus);
    s_pi = pi;
    MakeSongs(szFolder);
    PathCombineW(szFile, s_szRoot, L"clash");
    DeleteFileW(szFile);
    PathCombineW(szFile, s_szRoot, L"a file.bin");
    MakeSized(szFile, 200000);

    /* A whole folder. No file goes over before the server knows who it is from. */
    Key(VK_END);
    Key(VK_UP);
    CHECK_STR(NetworkLine(), L"Store");
    Key(VK_RETURN);
    AnswerWho(L"bar");
    CHECK(WaitForNetworkLine(L"This folder is empty."));
    PasteUpload(szFolder);
    CHECK(WaitForNetworkLine(L"my songs"));
    CHECK(strcmp(s_szStoreLog, "MKCOL /store/my%20songs 0\nMKCOL /store/my%20songs/deep%20%C3%A9 0\n"
        "PUT /store/my%20songs/deep%20%C3%A9/two.txt 20\nPUT /store/my%20songs/one.txt 10\n"
        "MKCOL /store/my%20songs/void 0\n") == 0);
    StoreDo("", "PUT", lstrcpyA(szPath, "/store/my%20songs/..%5C..%5Cevil.txt"), 3, NULL, 0);
    StoreDo("", "PUT", lstrcpyA(szPath, "/store/my%20songs/NUL"), 4, NULL, 0);
    StoreDo("", "PUT", lstrcpyA(szPath, "/store/my%20songs/gone.txt"), -1, NULL, 0);
    CheckFolderToFileManager();

    /* A file, and another in its place: the old one goes only when the new one is there. */
    s_szStoreLog[0] = '\0';
    PasteUpload(szFile);
    CHECK(WaitForNetworkLine(L"a file.bin"));
    CHECK(strcmp(s_szStoreLog, "PUT /store/a%20file.bin 200000\n") == 0);
    s_szStoreLog[0] = '\0';
    MakeSized(szFile, 70000);
    PasteUpload(szFile);
    CHECK(AnswerBox(IDYES));
    for (dwStart = GetTickCount(); strstr(s_szStoreLog, "MOVE ") == NULL && GetTickCount() - dwStart < WAIT_MS; )
        Sleep(50);
    Sleep(500);
    CHECK(WaitForNetworkLine(L"a file.bin"));
    psz = strstr(s_szStoreLog, ".tmp 70000\n");
    CHECK(psz != NULL && strncmp(s_szStoreLog, "PUT /store/a%20file.bin.", 24) == 0);
    CHECK(StoreFind("/store/a%20file.bin") != NULL && StoreFind("/store/a%20file.bin")->cb == 70000);
    CHECK(SendMessageW(GetDlgItem(s_hwndFrame, IDC_NET_LIST), LVM_GETITEMCOUNT, 0, 0) == 2);

    DeleteFileW(szFile);

    /* A file never takes the place of a folder: the server would drop the folder with all that is in it. */
    PathRemoveFileSpecW(szFile);
    PathAppendW(szFile, L"clash");
    MakeSized(szFile, 5);
    StoreDo("", "MKCOL", lstrcpyA(szPath, "/store/clash/"), 0, NULL, 0);
    StoreDo("", "PUT", lstrcpyA(szPath, "/store/clash/dear.txt"), 1, NULL, 0);
    Key(VK_F5);
    for (dwStart = GetTickCount(); GetTickCount() - dwStart < WAIT_MS &&
        SendMessageW(GetDlgItem(s_hwndFrame, IDC_NET_LIST), LVM_GETITEMCOUNT, 0, 0) != 3; )
        Sleep(50);
    Key(VK_HOME);
    CHECK_STR(NetworkLine(), L"clash");
    PasteUpload(szFile);
    CHECK(AnswerBox(IDYES));
    CHECK(AnswerBox(IDCANCEL));
    CHECK(StoreFind("/store/clash/dear.txt") != NULL);
    CHECK(StoreFind("/store/clash") != NULL && StoreFind("/store/clash")->fFolder);

    /* A server that only gives files out says so, and nothing changes. */
    Key(VK_BACK);
    CHECK(WaitForNetworkLine(L"Store"));
    Key(VK_UP);
    CHECK_STR(NetworkLine(), L"Songs");
    Key(VK_RETURN);
    CHECK(WaitForNetworkLine(L"other"));
    PasteUpload(szFile);
    CHECK(AnswerBox(IDCANCEL));
    CHECK_STR(NetworkLine(), L"other");

    DeleteFileW(szFile);
    DeleteSongs(szFolder);
    WritePrivateProfileStringW(L"Network", NULL, NULL, IniFile());
    PostMessageW(s_hwndFrame, WM_COMMAND, IDCANCEL, 0);
    CHECK(WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    s_hwndFrame = hwndFirst;
    s_pi = piFirst;
    closesocket(s_hWeb);
    closesocket(s_hStore);
}

static HWND s_hwndJobs;

static BOOL CALLBACK FindJobsProc(HWND hwnd, LPARAM lParam)
{
    DWORD idProcess;

    (void)lParam;
    GetWindowThreadProcessId(hwnd, &idProcess);
    if (idProcess == s_idSecond && GetDlgItem(hwnd, IDC_JOB_LIST) != NULL)
        s_hwndJobs = hwnd;
    return TRUE;
}

static BOOL WaitForShown(HWND hwnd, BOOL fShown)
{
    DWORD dwStart = GetTickCount();

    while (IsWindowVisible(hwnd) != fShown && GetTickCount() - dwStart < WAIT_MS)
        Sleep(20);
    Sleep(200);
    return IsWindowVisible(hwnd) == fShown;
}

/* As PMShell and File Manager do it: another program is started, and it only brings up the one there is. */
static void OpenNetworkAgain(void)
{
    WCHAR szCommand[MAX_PATH + 32], szDesktop[64];
    PROCESS_INFORMATION pi;
    STARTUPINFOW si;

    GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, szDesktop, sizeof(szDesktop), NULL);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.lpDesktop = szDesktop;
    wnsprintfW(szCommand, ARRAYSIZE(szCommand), L"\"%s\" /network ", s_szExe);
    CHECK(CreateProcessW(s_szExe, szCommand, NULL, NULL, FALSE, 0, NULL, s_szRoot, &si, &pi));
    CHECK(WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

/* Closing the window leaves an upload alone. Until it is done the folder opens again without a question; after that the
   way to the server is closed. */
static void an_upload_goes_on_when_the_window_is_closed(void)
{
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwndNetwork, hwndFirst = s_hwndFrame;
    WCHAR szPlace[128], szFile[MAX_PATH];
    int nStore = Listen(&s_hStore, StoreThread);
    DWORD dwStart;

    CHECK(nStore != 0);
    ZeroMemory(s_aStored, sizeof(s_aStored));
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"http://127.0.0.1:%d/store/|Store", nStore);
    WritePrivateProfileStringW(L"Network", L"1", szPlace, IniFile());
    s_hwndFrame = hwndNetwork = StartSecond(L"/network", &pi, &hwndFocus);
    s_pi = pi;
    Key(VK_END);
    Key(VK_UP);
    Key(VK_RETURN);
    AnswerWho(L"bar");
    CHECK(WaitForNetworkLine(L"This folder is empty."));

    s_fStoreHolds = TRUE;
    PathCombineW(szFile, s_szRoot, L"late.bin");
    MakeSized(szFile, 300000);
    PasteUpload(szFile);
    CHECK(WaitForNetworkText(L"Uploading late.bin"));
    CHECK_STR(NetworkLine(), L"This folder is empty.");

    /* Ctrl+J: the window with all of them, and the keyboard on the one that runs. */
    CtrlKey('J');
    s_hwndJobs = NULL;
    EnumDesktopWindows(GetThreadDesktop(GetCurrentThreadId()), FindJobsProc, 0);
    CHECK(s_hwndJobs != NULL && WaitForShown(s_hwndJobs, TRUE));
    s_hwndFrame = s_hwndJobs;
    CHECK(FocusWindow() == GetDlgItem(s_hwndJobs, IDC_JOB_LIST));
    CHECK(StrStrW(NameOf(GetDlgItem(s_hwndJobs, IDC_JOB_LIST), 1), L"late.bin") != NULL);
    SendMessageW(s_hwndJobs, WM_COMMAND, IDC_JOB_PAUSE, 0);
    CHECK_STR(TextOf(GetDlgItem(s_hwndJobs, IDC_JOB_PAUSE)), L"&Resume");
    SendMessageW(s_hwndJobs, WM_COMMAND, IDC_JOB_PAUSE, 0);
    CHECK_STR(TextOf(GetDlgItem(s_hwndJobs, IDC_JOB_PAUSE)), L"&Pause");
    Key(VK_ESCAPE);
    CHECK(WaitForShown(s_hwndJobs, FALSE));

    s_hwndFrame = hwndNetwork;
    PostMessageW(hwndNetwork, WM_COMMAND, IDCANCEL, 0);
    CHECK(WaitForShown(hwndNetwork, FALSE));
    OpenNetworkAgain();
    CHECK(WaitForShown(hwndNetwork, TRUE));
    CHECK_STR(TextOf(hwndNetwork), L"Store - Network");
    s_fStoreHolds = FALSE;
    CHECK(WaitForNetworkLine(L"late.bin"));
    CHECK(StoreFind("/store/late.bin") != NULL && StoreFind("/store/late.bin")->cb == 300000);

    /* A server that does not wait as long as the user pauses: all of the file goes again, in place of the old one. */
    s_nStoreSlow = 1;
    s_szStoreLog[0] = '\0';
    MakeSized(szFile, 6000000);
    PasteUpload(szFile);
    CHECK(AnswerBox(IDYES));
    Sleep(700);
    SendMessageW(s_hwndJobs, WM_COMMAND, IDC_JOB_PAUSE, 0);
    Sleep(500);
    s_nStoreSlow = 2;
    for (dwStart = GetTickCount(); s_nStoreSlow == 2 && GetTickCount() - dwStart < WAIT_MS; )
        Sleep(20);
    Sleep(300);
    CHECK(s_szStoreLog[0] == '\0');
    SendMessageW(s_hwndJobs, WM_COMMAND, IDC_JOB_PAUSE, 0);
    s_hwndFrame = s_hwndJobs;
    CHECK(WaitForNetworkText(L"The server did not wait that long. This file begins again."));
    s_hwndFrame = hwndNetwork;
    s_nStoreSlow = 0;
    for (dwStart = GetTickCount(); strstr(s_szStoreLog, "MOVE ") == NULL && GetTickCount() - dwStart < WAIT_MS; )
        Sleep(50);
    Sleep(500);
    CHECK(WaitForNetworkLine(L"late.bin"));
    CHECK(StoreFind("/store/late.bin") != NULL && StoreFind("/store/late.bin")->cb == 6000000);
    CHECK(SendMessageW(GetDlgItem(hwndNetwork, IDC_NET_LIST), LVM_GETITEMCOUNT, 0, 0) == 1);
    DeleteFileW(szFile);

    /* And one that ends while nobody is there. */
    s_fStoreHolds = TRUE;
    PathCombineW(szFile, s_szRoot, L"last.bin");
    MakeSized(szFile, 1000);
    PasteUpload(szFile);
    CHECK(WaitForNetworkText(L"Uploading last.bin"));
    PostMessageW(hwndNetwork, WM_COMMAND, IDCANCEL, 0);
    CHECK(WaitForShown(hwndNetwork, FALSE));
    s_fStoreHolds = FALSE;
    for (dwStart = GetTickCount(); lstrcmpW(TextOf(hwndNetwork), L"Network") != 0 && GetTickCount() - dwStart < WAIT_MS; )
        Sleep(50);
    CHECK(StoreFind("/store/last.bin") != NULL && StoreFind("/store/last.bin")->cb == 1000);
    CHECK_STR(TextOf(GetDlgItem(s_hwndJobs, IDC_NET_STATUS)), L"This transfer has completed.");
    CHECK(SendMessageW(GetDlgItem(s_hwndJobs, IDC_NET_PROGRESS), PBM_GETPOS, 0, 0) == 100);
    DeleteFileW(szFile);
    OpenNetworkAgain();
    CHECK(WaitForShown(hwndNetwork, TRUE));
    CHECK_STR(NetworkLine(), L"Store");
    Key(VK_RETURN);
    AnswerWho(NULL);

    WritePrivateProfileStringW(L"Network", NULL, NULL, IniFile());
    PostMessageW(hwndNetwork, WM_COMMAND, IDCANCEL, 0);
    CHECK(WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    s_hwndFrame = hwndFirst;
    s_pi = piFirst;
    closesocket(s_hStore);
}

/* The line in the folder of this PC, and the keyboard is there. */
static const WCHAR *LocalLine(void)
{
    HWND hwndList = GetDlgItem(s_hwndFrame, IDC_LOCAL_LIST);
    DWORD dwStart = GetTickCount();

    while (FocusWindow() != hwndList && GetTickCount() - dwStart < WAIT_MS)
        Sleep(10);
    CHECK(FocusWindow() == hwndList);
    return NameOf(hwndList, 1 + (int)SendMessageW(hwndList, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_FOCUSED));
}

/* Ctrl+2: a folder of this PC beside that of the server, and what goes from one to the other asks for no folder. */
static void two_folders_of_a_server_and_this_pc(void)
{
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwndFirst = s_hwndFrame;
    WCHAR szPlace[128], szFolder[MAX_PATH], szFile[MAX_PATH];
    int nStore = Listen(&s_hStore, StoreThread);
    DWORD dwStart;

    CHECK(nStore != 0);
    ZeroMemory(s_aStored, sizeof(s_aStored));
    lstrcpyA(s_aStored[0].szPath, "/store/there.txt");
    s_aStored[0].cb = 30;
    wnsprintfW(szPlace, ARRAYSIZE(szPlace), L"http://127.0.0.1:%d/store/|Store", nStore);
    WritePrivateProfileStringW(L"Network", L"1", szPlace, IniFile());
    PathCombineW(szFolder, s_szRoot, L"pair & co");
    CreateDirectoryW(szFolder, NULL);
    PathCombineW(szFile, szFolder, L"here.txt");
    MakeSized(szFile, 40);
    WritePrivateProfileStringW(L"Settings", L"NetworkLocalFolder", szFolder, IniFile());
    s_hwndFrame = StartSecond(L"/network", &pi, &hwndFocus);
    s_pi = pi;
    CHECK(!IsWindowVisible(GetDlgItem(s_hwndFrame, IDC_LOCAL_LIST)));
    Key(VK_END);
    Key(VK_UP);
    Key(VK_RETURN);
    AnswerWho(L"bar");
    CHECK(WaitForNetworkLine(L"there.txt"));

    CtrlKey('2');
    CHECK_STR(LocalLine(), L"here.txt");
    CHECK_STR(TextOf(GetDlgItem(s_hwndFrame, IDC_LOCAL_LABEL)), L"T&his PC, pair && co:");
    CtrlKey('U');
    for (dwStart = GetTickCount(); StoreFind("/store/here.txt") == NULL && GetTickCount() - dwStart < WAIT_MS; )
        Sleep(50);
    CHECK(StoreFind("/store/here.txt") != NULL && StoreFind("/store/here.txt")->cb == 40);

    /* The server has it in its list, and the keyboard is where it was: so it is said. */
    CHECK(WaitForNetworkText(L"This transfer has completed."));
    for (dwStart = GetTickCount(); GetTickCount() - dwStart < WAIT_MS &&
        SendMessageW(GetDlgItem(s_hwndFrame, IDC_NET_LIST), LVM_GETITEMCOUNT, 0, 0) != 2; )
        Sleep(50);
    CHECK_STR(LocalLine(), L"here.txt");
    Key(VK_F6);
    Key(VK_END);
    CHECK_STR(NetworkLine(), L"there.txt");
    CtrlKey('S');
    CHECK(WaitForNetworkText(L"there.txt is saved."));
    PathCombineW(szFile, szFolder, L"there.txt");
    CHECK(SizeOfFile(szFile) == 30);
    CHECK_STR(NetworkLine(), L"there.txt");
    Key(VK_F6);
    Key(VK_END);
    CHECK_STR(LocalLine(), L"there.txt");

    /* Up, where it was; and in again. */
    Key(VK_BACK);
    CHECK_STR(LocalLine(), L"pair & co");
    Key(VK_RETURN);
    CHECK_STR(LocalLine(), L"here.txt");
    CtrlKey('1');
    CHECK_STR(NetworkLine(), L"there.txt");
    CHECK(!IsWindowVisible(GetDlgItem(s_hwndFrame, IDC_LOCAL_LIST)));

    DeleteFileW(szFile);
    PathCombineW(szFile, szFolder, L"here.txt");
    DeleteFileW(szFile);
    CHECK(RemoveDirectoryW(szFolder));
    WritePrivateProfileStringW(L"Network", NULL, NULL, IniFile());
    PostMessageW(s_hwndFrame, WM_COMMAND, IDCANCEL, 0);
    CHECK(WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    s_hwndFrame = hwndFirst;
    s_pi = piFirst;
    closesocket(s_hStore);
}

/* The name comes from the address by itself, and one that the user has written stays. */
static void CheckNames(HWND hwndDialog)
{
    static const struct { const WCHAR *pszAddress; const WCHAR *pszName; } c_a[] = {
        { L"https://www.example.com/synths/", L"example" },
        { L"https://files.example.net/", L"files.example" },
        { L"http://example.co.uk:8080/a.b/c", L"example" },
        { L"ftp.example.org", L"example" },
        { L"ftp://me@example.org/pub", L"example" },
        { L"https://192.168.1.20:5006/dav", L"192.168.1.20" },
        { L"https://", L"" },
        { L"nas", L"nas" },
    };
    HWND hwndPath = GetDlgItem(hwndDialog, IDC_NET_PATH);
    HWND hwndName = GetDlgItem(hwndDialog, IDC_NET_NAME);
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_a); i++)
    {
        SendMessageW(hwndPath, WM_SETTEXT, 0, (LPARAM)c_a[i].pszAddress);
        CHECK_STR(TextOf(hwndName), c_a[i].pszName);
    }

    SendMessageW(hwndName, WM_CHAR, L'x', 0);
    SendMessageW(hwndPath, WM_SETTEXT, 0, (LPARAM)L"https://example.com/");
    CHECK_STR(TextOf(hwndName), L"xnas");
    SendMessageW(hwndName, WM_SETTEXT, 0, (LPARAM)L"");
}

static void CheckSelectAll(HWND hwndEdit)
{
    DWORD dwFrom = 0, dwTo = 0;

    SetForegroundWindow(GetParent(hwndEdit));
    SendMessageW(GetParent(hwndEdit), WM_NEXTDLGCTL, (WPARAM)hwndEdit, TRUE);
    SendMessageW(hwndEdit, EM_SETSEL, 0, 0);
    CHECK(FocusWindow() == hwndEdit);
    CtrlKey('A');
    SendMessageW(hwndEdit, EM_GETSEL, (WPARAM)&dwFrom, (LPARAM)&dwTo);
    CHECK(dwFrom == 0 && dwTo != 0 && dwTo == (DWORD)SendMessageW(hwndEdit, WM_GETTEXTLENGTH, 0, 0));
}

/* ---- A device on the network, and one that lies ---- */

static SOCKET s_hDevice = INVALID_SOCKET, s_hSsdp = INVALID_SOCKET;
static IN_ADDR s_addrOwn;
static int s_nDevicePort;

/* Two descriptions: of the radio, whose page is said to be on another computer, and of the liar. */
static DWORD WINAPI DeviceThread(void *pv)
{
    char szAsk[2048], szAnswer[2048], szBody[1024];
    SOCKET h;
    int cb;

    (void)pv;
    while ((h = accept(s_hDevice, NULL, NULL)) != INVALID_SOCKET)
    {
        cb = recv(h, szAsk, sizeof(szAsk) - 1, 0);
        szAsk[max(cb, 0)] = '\0';
        snprintf(szBody, sizeof(szBody), "<root xmlns=\"urn:schemas-upnp-org:device-1-0\"><device>"
            "<deviceType>urn:schemas-upnp-org:device:MediaRenderer:1</deviceType><friendlyName>%s &amp; Co %lu"
            "</friendlyName><UDN>uuid:%s-%lu</UDN><presentationURL>http://192.0.2.1/page</presentationURL></device></root>",
            strstr(szAsk, "/radio.xml") ? "Radio" : "Liar", GetCurrentProcessId(),
            strstr(szAsk, "/radio.xml") ? "radio" : "liar", GetCurrentProcessId());
        snprintf(szAnswer, sizeof(szAnswer), "HTTP/1.1 200 OK\r\nContent-Type: text/xml\r\nContent-Length: %d\r\n"
            "Connection: close\r\n\r\n%s", (int)strlen(szBody), szBody);
        send(h, szAnswer, (int)strlen(szAnswer), 0);
        shutdown(h, SD_SEND);
        while (recv(h, szAsk, sizeof(szAsk), 0) > 0)
            ;
        closesocket(h);
    }
    return 0;
}

/* Answers each search: with the radio at our address, and with a liar at one that is not where the answer is from. */
static DWORD WINAPI SsdpThread(void *pv)
{
    char szAsk[2048], szAnswer[512];
    struct sockaddr_in sa;
    int cbFrom = sizeof(sa), cb, i;

    (void)pv;
    while ((cb = recvfrom(s_hSsdp, szAsk, sizeof(szAsk) - 1, 0, (struct sockaddr *)&sa, &cbFrom)) != SOCKET_ERROR ||
        WSAGetLastError() == WSAECONNRESET)
    {
        szAsk[max(cb, 0)] = '\0';
        for (i = 0; strncmp(szAsk, "M-SEARCH", 8) == 0 && i < 2; i++)
        {
            snprintf(szAnswer, sizeof(szAnswer), "HTTP/1.1 200 OK\r\nST: upnp:rootdevice\r\nLocation: http://%s:%d/%s\r\n\r\n",
                i == 0 ? "127.0.0.1" : inet_ntoa(s_addrOwn), s_nDevicePort, i == 0 ? "liar.xml" : "radio.xml");
            sendto(s_hSsdp, szAnswer, (int)strlen(szAnswer), 0, (struct sockaddr *)&sa, sizeof(sa));
        }
        cbFrom = sizeof(sa);
    }
    return 0;
}

/* FALSE if this computer is in no network. */
static BOOL StartDevice(void)
{
    struct { IN_ADDR group, own; } join;
    struct sockaddr_in sa;
    struct hostent *phe;
    char szHost[256];
    int cb = sizeof(sa);
    BOOL fOn = TRUE;
    WSADATA wsa;

    ZeroMemory(&sa, sizeof(sa));
    sa.sin_family = AF_INET;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0 || gethostname(szHost, sizeof(szHost)) != 0 ||
        (phe = gethostbyname(szHost)) == NULL || phe->h_addr_list[0] == NULL || (BYTE)phe->h_addr_list[0][0] == 127)
        return FALSE;
    CopyMemory(&s_addrOwn, phe->h_addr_list[0], sizeof(s_addrOwn));

    s_hDevice = socket(AF_INET, SOCK_STREAM, 0);
    if (bind(s_hDevice, (struct sockaddr *)&sa, sizeof(sa)) != 0 || listen(s_hDevice, 8) != 0 ||
        getsockname(s_hDevice, (struct sockaddr *)&sa, &cb) != 0)
        return FALSE;
    s_nDevicePort = ntohs(sa.sin_port);

    /* 12 is IP_ADD_MEMBERSHIP of Winsock 2. The service of Windows listens there too. */
    s_hSsdp = socket(AF_INET, SOCK_DGRAM, 0);
    setsockopt(s_hSsdp, SOL_SOCKET, SO_REUSEADDR, (const char *)&fOn, sizeof(fOn));
    sa.sin_port = htons(1900);
    join.group.s_addr = inet_addr("239.255.255.250");
    join.own = s_addrOwn;
    if (bind(s_hSsdp, (struct sockaddr *)&sa, sizeof(sa)) != 0 ||
        setsockopt(s_hSsdp, IPPROTO_IP, 12, (const char *)&join, sizeof(join)) != 0)
        return FALSE;
    CloseHandle(CreateThread(NULL, 0, DeviceThread, NULL, 0, NULL));
    CloseHandle(CreateThread(NULL, 0, SsdpThread, NULL, 0, NULL));
    return TRUE;
}

/* Goes to the line with this name, which may still come. */
static BOOL GoToNetworkLine(const WCHAR *pszLine, DWORD dwWait)
{
    DWORD dwStart = GetTickCount();
    int i;

    do
    {
        Key(VK_HOME);
        for (i = 0; i < 60; i++)
        {
            if (s_fShow)
                printf("    line \"%ls\"\n", NetworkLine());
            if (lstrcmpW(NetworkLine(), pszLine) == 0 || lstrcmpW(NetworkLine(), L"Add a place...") == 0)
                break;
            Key(VK_DOWN);
        }
        if (lstrcmpW(NetworkLine(), pszLine) == 0)
            return TRUE;
        Sleep(200);
    }
    while (GetTickCount() - dwStart < dwWait);
    return FALSE;
}

/* Only if the user wants it. What leads to another address than the one that answered is not followed, or opened. */
static void devices_on_the_network_are_shown_if_wanted(void)
{
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwndFirst = s_hwndFrame;
    WCHAR szRadio[64], szLiar[64];

    if (!StartDevice())
    {
        printf("  no network here, devices are not tested\n");
        return;
    }
    wnsprintfW(szRadio, ARRAYSIZE(szRadio), L"Radio & Co %u", GetCurrentProcessId());
    wnsprintfW(szLiar, ARRAYSIZE(szLiar), L"Liar & Co %u", GetCurrentProcessId());

    s_hwndFrame = StartSecond(L"/network", &pi, &hwndFocus);
    s_pi = pi;
    Sleep(1500);
    CHECK(!GoToNetworkLine(szRadio, 0));
    StopSecond(s_hwndFrame, &pi);

    WritePrivateProfileStringW(L"Settings", L"FindMediaDevices", L"1", IniFile());
    s_hwndFrame = StartSecond(L"/network", &pi, &hwndFocus);
    s_pi = pi;
    CHECK(GoToNetworkLine(szRadio, WAIT_MS));
    Key(VK_RETURN);
    CHECK(AnswerBox(IDCANCEL));     /* it has no page of its own, and OK is the only button */
    CHECK_STR(NetworkLine(), szRadio);
    CHECK(!GoToNetworkLine(szLiar, 0));
    StopSecond(s_hwndFrame, &pi);

    WritePrivateProfileStringW(L"Settings", L"FindMediaDevices", NULL, IniFile());
    closesocket(s_hSsdp);
    closesocket(s_hDevice);
    s_pi = piFirst;
    s_hwndFrame = hwndFirst;
}

/* This PC itself is the computer: its folders differ, but there is always a line, and the way back leads to it. */
static void the_network_window_goes_in_and_back_and_keeps_places(void)
{
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwndDialog, hwndFirst = s_hwndFrame;
    WCHAR szLine[256];
    DWORD dwStart;

    WritePrivateProfileStringW(L"Network", L"1", L"\\\\127.0.0.1|This one", IniFile());
    s_hwndFrame = StartSecond(L"/network", &pi, &hwndFocus);
    s_pi = pi;
    CHECK(NetworkLine()[0] != L'\0');
    CHECK(IsNotNeeded(L"/network"));

    Key(VK_END);
    CHECK_STR(NetworkLine(), L"Add a place...");
    Key(VK_UP);
    CHECK_STR(NetworkLine(), L"This one");
    CHECK(!IsWindowEnabled(GetDlgItem(s_hwndFrame, IDC_NET_DRIVE)));

    Key(VK_RETURN);
    CHECK_STR(TextOf(s_hwndFrame), L"This one - Network");
    dwStart = GetTickCount();
    while ((BeginsWith(NetworkLine(), L"Looking at") || BeginsWith(NetworkLine(), L"This one"))
        && GetTickCount() - dwStart < WAIT_MS)
        Sleep(100);
    CHECK(!BeginsWith(NetworkLine(), L"Looking at"));
    CHECK(NetworkLine()[0] != L'\0');
    Key(VK_BACK);
    CHECK_STR(TextOf(s_hwndFrame), L"Network");
    CHECK_STR(NetworkLine(), L"This one");

    Key(VK_DELETE);
    CHECK_STR(NetworkLine(), L"Add a place...");
    CHECK(!GetPrivateProfileStringW(L"Network", L"1", L"", szLine, ARRAYSIZE(szLine), IniFile()));

    PostMessageW(s_hwndFrame, WM_COMMAND, IDOK, 0);
    hwndDialog = FindDeleteDialog();
    CHECK(hwndDialog != NULL);
    CheckNames(hwndDialog);
    SendMessageW(GetDlgItem(hwndDialog, IDC_NET_PATH), WM_SETTEXT, 0, (LPARAM)L"smb://nas/music/");
    CheckSelectAll(GetDlgItem(hwndDialog, IDC_NET_PATH));
    PostMessageW(hwndDialog, WM_COMMAND, IDOK, 0);
    Settle();
    CHECK_STR(NetworkLine(), L"nas\\music");

    /* F2 gives it another name, and leaves the address alone. */
    PostMessageW(FocusWindow(), WM_KEYDOWN, VK_F2, 1);
    hwndDialog = FindDeleteDialog();
    CHECK(hwndDialog != NULL);
    CHECK(FocusWindow() == GetDlgItem(hwndDialog, IDC_NET_NAME));
    CHECK_STR(TextOf(GetDlgItem(hwndDialog, IDC_NET_PATH)), L"\\\\nas\\music");
    CHECK_STR(TextOf(FocusWindow()), L"nas\\music");
    SendMessageW(FocusWindow(), WM_SETTEXT, 0, (LPARAM)L"Songs");
    PostMessageW(hwndDialog, WM_COMMAND, IDOK, 0);
    Settle();
    CHECK_STR(NetworkLine(), L"Songs");
    GetPrivateProfileStringW(L"Network", L"1", L"", szLine, ARRAYSIZE(szLine), IniFile());
    CHECK_STR(szLine, L"\\\\nas\\music|Songs");
    CHECK(!GetPrivateProfileStringW(L"Network", L"2", L"", szLine, ARRAYSIZE(szLine), IniFile()));
    PostMessageW(FocusWindow(), WM_KEYDOWN, VK_F2, 1);
    hwndDialog = FindDeleteDialog();
    SendMessageW(FocusWindow(), WM_SETTEXT, 0, (LPARAM)L"");
    PostMessageW(hwndDialog, WM_COMMAND, IDOK, 0);
    Settle();
    CHECK_STR(NetworkLine(), L"nas\\music");
    WritePrivateProfileStringW(L"Network", NULL, NULL, IniFile());

    /* A folder can have a drive letter. Windows asks for it, and nothing is connected here. */
    CHECK(IsWindowEnabled(GetDlgItem(s_hwndFrame, IDC_NET_DRIVE)));
    hwndDialog = OpenDriveDialog();
    CHECK(hwndDialog != s_hwndFrame);
    PostMessageW(hwndDialog, WM_CLOSE, 0, 0);
    dwStart = GetTickCount();
    while (IsWindow(hwndDialog) && GetTickCount() - dwStart < WAIT_MS)
        Sleep(50);
    Settle();
    CHECK_STR(NetworkLine(), L"nas\\music");

    PostMessageW(s_hwndFrame, WM_COMMAND, IDCANCEL, 0);
    CHECK(WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    s_pi = piFirst;
    s_hwndFrame = hwndFirst;
}

/* It asked once more for the folder, for each file in it, and for the one that is write protected. */
static void deleting_for_good_asks_once(void)
{
    WCHAR szArguments[MAX_PATH + 16];
    PROCESS_INFORMATION pi, piFirst = s_pi;
    HWND hwndFocus, hwndFirst = s_hwndFrame;
    DWORD dwStart;

    CreateDirectoryW(InRoot(L"files\\Beta\\bin"), NULL);
    CreateDirectoryW(InRoot(L"files\\Beta\\bin\\old things"), NULL);
    MakeFile(L"files\\Beta\\bin\\old things\\one.txt", "1");
    MakeFile(L"files\\Beta\\bin\\old things\\two.txt", "2");
    SetFileAttributesW(InRoot(L"files\\Beta\\bin\\old things\\two.txt"), FILE_ATTRIBUTE_READONLY);

    /* With a space at the end, as PowerShell starts it: the quotes stayed on, and it said there is no such folder. */
    wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/select \"%s\" ", InRoot(L"files\\Beta\\bin\\old things"));
    s_hwndFrame = StartSecond(szArguments, &pi, &hwndFocus);
    s_pi = pi;
    WithShift(SayYesToDelete);
    CHECK_STR(s_szQuestion, L"Delete \"old things\" and everything in it for good?");

    dwStart = GetTickCount();
    while (PathFileExistsW(InRoot(L"files\\Beta\\bin\\old things")) && GetTickCount() - dwStart < WAIT_MS)
        Sleep(50);
    CHECK(!PathFileExistsW(InRoot(L"files\\Beta\\bin\\old things")));

    Settle();
    StopSecond(s_hwndFrame, &pi);
    s_pi = piFirst;
    s_hwndFrame = hwndFirst;
    SetFileAttributesW(InRoot(L"files\\Beta\\bin\\old things\\two.txt"), FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryW(InRoot(L"files\\Beta\\bin"));
}

/* Windows+E twice, or a folder that is opened again: two windows of the same place are one too many. */
static void one_place_has_one_window(void)
{
    WCHAR szArguments[MAX_PATH + 16];
    PROCESS_INFORMATION pi;
    HWND hwndFocus, hwndFrame;
    HANDLE hFile;

    CreateDirectoryW(InRoot(L"files\\Alpha\\once"), NULL);
    wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/start \"%s\"", InRoot(L"files\\Alpha\\once"));
    hwndFrame = StartSecond(szArguments, &pi, &hwndFocus);
    ShowWindow(hwndFrame, SW_MINIMIZE);
    CHECK(IsNotNeeded(szArguments));
    CHECK(!IsIconic(hwndFrame));

    wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/folder \"%s\"", InRoot(L"files\\Alpha\\ONCE\\"));
    CHECK(IsNotNeeded(szArguments));
    CHECK(IsNotNeeded(szArguments));

    /* A download: the file is newer than the window. */
    hFile = CreateFileW(InRoot(L"files\\Alpha\\once\\new.txt"), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CloseHandle(hFile);
    wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/select \"%s\"", InRoot(L"files\\Alpha\\once\\new.txt"));
    CHECK(IsNotNeeded(szArguments));
    Sleep(1000);
    CheckOnlyChosen(FocusOf(hwndFrame), L"new.txt");
    StopSecond(hwndFrame, &pi);
    DeleteFileW(InRoot(L"files\\Alpha\\once\\new.txt"));
    RemoveDirectoryW(InRoot(L"files\\Alpha\\once"));

    hwndFrame = StartSecond(L"/drives", &pi, &hwndFocus);
    SendMessageW(hwndFrame, WM_SETFOCUS, 0, 0);
    CHECK(IsNotNeeded(L"/drives"));
    CHECK(IsDriveBar(FocusOf(hwndFrame)));
    StopSecond(hwndFrame, &pi);

    /* The folder of last time. */
    hwndFrame = StartSecond(L"", &pi, &hwndFocus);
    CHECK(IsNotNeeded(L""));
    StopSecond(hwndFrame, &pi);
}

static BOOL MakeLink(const WCHAR *pszLink, const WCHAR *pszTarget)
{
    IShellLinkW *psl;
    IPersistFile *ppf;
    BOOL fSaved = FALSE;

    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&psl)))
        return FALSE;
    IShellLinkW_SetPath(psl, pszTarget);
    if (SUCCEEDED(IShellLinkW_QueryInterface(psl, &IID_IPersistFile, (void **)&ppf)))
    {
        fSaved = SUCCEEDED(IPersistFile_Save(ppf, pszLink, TRUE));
        IPersistFile_Release(ppf);
    }
    IShellLinkW_Release(psl);
    return fSaved;
}

static BOOL WaitForTitle(HWND hwndFrame, const WCHAR *pszPart)
{
    WCHAR szTitle[2 * MAX_PATH] = L"";
    DWORD dwStart = GetTickCount();

    while (GetTickCount() - dwStart < WAIT_MS && StrStrIW(szTitle, pszPart) == NULL)
    {
        Sleep(100);
        SendMessageW(hwndFrame, WM_GETTEXT, ARRAYSIZE(szTitle), (LPARAM)szTitle);
    }
    if (GetTickCount() - dwStart > 5000)
        printf("  the title took %lu ms\n", GetTickCount() - dwStart);
    if (s_fShow)
        printf("    \"%ls\"\n", szTitle);
    return StrStrIW(szTitle, pszPart) != NULL;
}

/* Enter on the shortcut in the folder "links", and the wait for the folder it is for. */
static void OpenLink(const WCHAR *pszTarget)
{
    WCHAR szArguments[MAX_PATH + 16];
    PROCESS_INFORMATION pi;
    HWND hwndFocus, hwndFrame;
    int iLast, i, iTry;

    CHECK(MakeLink(InRoot(L"files\\Beta\\links\\Zz top.lnk"), pszTarget));
    wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/start \"%s\"", InRoot(L"files\\Beta\\links"));
    hwndFrame = StartSecond(szArguments, &pi, &hwndFocus);
    CHECK(GetDlgCtrlID(hwndFocus) == IDC_FILELIST);
    /* As in EnterFolder: the list can be emptied to be read again just before the key comes. */
    for (iTry = 0; iTry < 2; iTry++)
    {
        iLast = (int)SendMessageW(hwndFocus, LB_GETCOUNT, 0, 0) - 1;
        SendMessageW(hwndFocus, LB_SETSEL, FALSE, -1);
        SendMessageW(hwndFocus, LB_SETSEL, TRUE, iLast);
        SendMessageW(hwndFocus, LB_SETCARETINDEX, (WPARAM)iLast, 0);
        PostMessageW(hwndFocus, WM_KEYDOWN, VK_RETURN, 1);
        if (WaitForTitle(hwndFrame, pszTarget))
            break;
        printf("  Enter on the shortcut did nothing, %d lines\n", iLast + 1);
    }
    CHECK(iTry < 2);

    /* It waits for the files, a third of a second at most. */
    for (i = 0; i < 20 && GetDlgCtrlID(FocusOf(hwndFrame)) != IDC_FILELIST; i++)
        Sleep(50);
    CHECK(GetDlgCtrlID(FocusOf(hwndFrame)) == IDC_FILELIST);
    StopSecond(hwndFrame, &pi);
}

/* Windows opened it in a window of its own, or with NordVPN, which puts its command first in the menu for folders. */
static void a_shortcut_to_a_folder_opens_as_that_folder(void)
{
    WCHAR szArguments[MAX_PATH + 16];
    WCHAR szNetwork[MAX_PATH];
    PROCESS_INFORMATION pi;
    HWND hwndFocus, hwndFrame;

    CreateDirectoryW(InRoot(L"files\\Beta\\links"), NULL);
    CreateDirectoryW(InRoot(L"files\\Beta\\its target"), NULL);
    MakeFile(L"files\\Beta\\its target\\inside.txt", "");
    CHECK(SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)));
    OpenLink(InRoot(L"files\\Beta\\its target"));

    /* On the network a folder needs a number before it can be shown: without one, memory of others was read. */
    wnsprintfW(szNetwork, MAX_PATH, L"\\\\localhost\\%c$%s", s_szRoot[0], InRoot(L"files\\Beta\\its target") + 2);
    if (PathIsDirectoryW(szNetwork))
    {
        OpenLink(szNetwork);
        wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/folder \"%s\"", szNetwork);
        hwndFrame = StartSecond(szArguments, &pi, &hwndFocus);
        CHECK(WaitForTitle(hwndFrame, szNetwork));
        CHECK(IsNotNeeded(szArguments));
        StopSecond(hwndFrame, &pi);
    }
    else
        printf("     (no network path here)\n");
    CoUninitialize();

    DeleteFileW(InRoot(L"files\\Beta\\links\\Zz top.lnk"));
    DeleteFileW(InRoot(L"files\\Beta\\its target\\inside.txt"));
    RemoveDirectoryW(InRoot(L"files\\Beta\\links"));
    RemoveDirectoryW(InRoot(L"files\\Beta\\its target"));
}

/* What a browser does. On a hidden desktop Windows finds no folder window, not even Explorer's. */
static DWORD WINAPI AskAsBrowser(void *pv)
{
    WCHAR szArguments[MAX_PATH + 16];
    PROCESS_INFORMATION pi;
    LPITEMIDLIST pidl = NULL;
    HWND hwndFocus, hwndFrame;
    DWORD dwStart;

    (void)pv;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/folder \"%s\"", InRoot(L"files"));
    hwndFrame = StartSecond(szArguments, &pi, &hwndFocus);
    CHECK(SUCCEEDED(SHParseDisplayName(InRoot(L"files\\second.txt"), NULL, &pidl, 0, NULL)));
    dwStart = GetTickCount();
    CHECK(SHOpenFolderAndSelectItems(pidl, 0, NULL, 0) == S_OK);
    CHECK(GetTickCount() - dwStart < 5000);
    ILFree(pidl);
    Sleep(1000);
    CheckOnlyChosen(hwndFocus, L"second.txt");
    StopSecond(hwndFrame, &pi);
    CoUninitialize();
    return 0;
}

/* "Show in folder" of a browser. Up to 0.5.3 the folder opened, the browser waited 20 seconds, and nothing was chosen. */
static void a_program_shows_a_file_in_its_folder(void)
{
    WCHAR szArguments[MAX_PATH + 16];
    PROCESS_INFORMATION pi;
    HWND hwndFocus, hwndFrame;
    HANDLE hThread;

    wnsprintfW(szArguments, ARRAYSIZE(szArguments), L"/select \"%s\"", InRoot(L"files\\second.txt"));
    hwndFrame = StartSecond(szArguments, &pi, &hwndFocus);
    CheckOnlyChosen(hwndFocus, L"second.txt");
    StopSecond(hwndFrame, &pi);

    /* A new thread begins on the desktop everybody sees. */
    if (s_fSeen && (hThread = CreateThread(NULL, 0, AskAsBrowser, NULL, 0, NULL)) != NULL)
    {
        WaitForSingleObject(hThread, INFINITE);
        CloseHandle(hThread);
    }
}

/* File Manager does not show hidden folders unless told to, nor what is in them. */
static BOOL IsInHiddenFolder(const WCHAR *pszPath)
{
    WCHAR szPath[MAX_PATH];

    lstrcpynW(szPath, pszPath, MAX_PATH);
    while (!PathIsRootW(szPath))
    {
        DWORD dwAttrs = GetFileAttributesW(szPath);

        if (dwAttrs != INVALID_FILE_ATTRIBUTES && (dwAttrs & FILE_ATTRIBUTE_HIDDEN))
            return TRUE;
        if (!PathRemoveFileSpecW(szPath))
            break;
    }
    return FALSE;
}

/* --only NAME runs the tests with this in their name. --part N M runs part N of M: tests that stand together, as some
   go on from where the one before ended. */
static int s_iPart = 1, s_cParts = 1, s_iTest, s_cTests;

static BOOL Start(const WCHAR *pszWork)
{
    static WCHAR s_szCommand[2 * MAX_PATH + 16];
    WCHAR szDesktop[64];
    STARTUPINFOW si;
    HDESK hDesktop;
    DWORD dwStart;

    wnsprintfW(szDesktop, 64, L"winfile-tests-%u", GetCurrentProcessId());
    hDesktop = CreateDesktopW(szDesktop, NULL, NULL, 0, GENERIC_ALL, NULL);
    if (hDesktop == NULL || !SetThreadDesktop(hDesktop))
        return FALSE;

    wnsprintfW(s_szRoot, MAX_PATH, L"%s\\%s", pszWork, szDesktop);
    if (SHCreateDirectoryExW(NULL, s_szRoot, NULL) != ERROR_SUCCESS)
        return FALSE;

    CreateDirectoryW(InRoot(L"settings"), NULL);
    CreateDirectoryW(InRoot(L"settings\\Microsoft"), NULL);
    CreateDirectoryW(InRoot(L"settings\\Microsoft\\WinFile"), NULL);
    CreateDirectoryW(InRoot(L"files"), NULL);

    /* Go To looks through this folder, and not through the whole drive. */
    WritePrivateProfileStringW(L"Settings", L"CachedPath", s_szRoot, IniFile());
    CreateDirectoryW(InRoot(L"files\\Alpha"), NULL);
    CreateDirectoryW(InRoot(L"files\\Alpha\\Inner"), NULL);
    CreateDirectoryW(InRoot(L"files\\Beta"), NULL);
    MakeFile(L"files\\hello.txt", "Hello there");
    MakeFile(L"files\\second.txt", "");
    MakeFile(L"files\\Alpha\\third.txt", "");

    /* File Manager keeps its settings where APPDATA points. */
    SetEnvironmentVariableW(L"APPDATA", InRoot(L"settings"));

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.lpDesktop = szDesktop;
    /* The first tests go into Alpha, and all after them begin there. */
    wnsprintfW(s_szCommand, ARRAYSIZE(s_szCommand), L"\"%s\" \"%s\"", s_szExe,
        InRoot(s_iPart == 1 ? L"files" : L"files\\Alpha"));
    if (!CreateProcessW(s_szExe, s_szCommand, NULL, NULL, FALSE, 0, NULL, s_szRoot, &si, &s_pi))
        return FALSE;

    for (dwStart = GetTickCount(); s_hwndFrame == NULL && GetTickCount() - dwStart < WAIT_MS; Sleep(50))
        EnumDesktopWindows(hDesktop, FindFrameProc, (LPARAM)&s_hwndFrame);

    if (s_hwndFrame == NULL)
        return FALSE;

    Sleep(500);
    Settle();
    return TRUE;
}

/* Windows XP starts no program that asks its C runtime for a function that
   came later, and those that File Manager could ask for all end in "_s". */
static void nothing_is_asked_of_the_runtime_that_windows_xp_lacks(void)
{
    BYTE *pb = (BYTE *)LoadLibraryExW(s_szExe, NULL, DONT_RESOLVE_DLL_REFERENCES);
    const IMAGE_NT_HEADERS *pnt;
    const IMAGE_IMPORT_DESCRIPTOR *pDll;
    UINT cDlls = 0;

    CHECK(pb != NULL);
    if (pb == NULL)
        return;

    pnt = (const IMAGE_NT_HEADERS *)(pb + ((const IMAGE_DOS_HEADER *)pb)->e_lfanew);
    pDll = (const IMAGE_IMPORT_DESCRIPTOR *)(pb
        + pnt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);

    for (; pDll->Name != 0; pDll++, cDlls++)
    {
        const IMAGE_THUNK_DATA *pThunk = (const IMAGE_THUNK_DATA *)(pb + pDll->OriginalFirstThunk);

        if (lstrcmpiA((const char *)(pb + pDll->Name), "msvcrt.dll") != 0)
            continue;

        for (; pThunk->u1.AddressOfData != 0; pThunk++)
        {
            const char *pszName;
            int cch;

            if (IMAGE_SNAP_BY_ORDINAL(pThunk->u1.Ordinal))
                continue;
            pszName = (const char *)((const IMAGE_IMPORT_BY_NAME *)(pb + pThunk->u1.AddressOfData))->Name;
            cch = lstrlenA(pszName);
            if (cch > 2 && lstrcmpA(pszName + cch - 2, "_s") == 0)
                Check(FALSE, pszName, __LINE__);
        }
    }

    CHECK(cDlls > 0);
    FreeLibrary((HMODULE)pb);
}

/* The pictures for scaled screens are made from the small ones that are in the program. */
/* "/desktopmenu": what Windows has for the empty spot of the desktop, and no window of File Manager. Nothing is chosen. */
static void the_menu_of_the_desktop_comes_up_alone_and_goes(void)
{
    WCHAR szCommand[2 * MAX_PATH + 32], szDesktop[64];
    PROCESS_INFORMATION pi;
    STARTUPINFOW si;
    HWND hwndMenu;
    HMENU hMenu;
    DWORD dwStart = GetTickCount();

    GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, szDesktop, sizeof(szDesktop), NULL);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.lpDesktop = szDesktop;
    wnsprintfW(szCommand, ARRAYSIZE(szCommand), L"\"%s\" /desktopmenu 40 60", s_szExe);
    CHECK(CreateProcessW(s_szExe, szCommand, NULL, NULL, FALSE, 0, NULL, s_szRoot, &si, &pi));

    /* Another menu may be on its way out. */
    do
    {
        DWORD idProcess = 0;

        Sleep(50);
        hwndMenu = FindOpenMenu(NULL);
        if (hwndMenu != NULL)
            GetWindowThreadProcessId(hwndMenu, &idProcess);
        if (idProcess != pi.dwProcessId)
            hwndMenu = NULL;
    } while (hwndMenu == NULL && GetTickCount() - dwStart < WAIT_MS);
    CHECK(hwndMenu != NULL);

    hMenu = MenuOf(hwndMenu);
    CHECK(GetMenuItemCount(hMenu) > 0);
    CHECK(!(GetMenuState(hMenu, 0, MF_BYPOSITION) & MF_SEPARATOR));
    if (hwndMenu != NULL)
        PostMessageW(hwndMenu, WM_KEYDOWN, VK_ESCAPE, 0);
    CHECK(WaitForSingleObject(pi.hProcess, WAIT_MS) == WAIT_OBJECT_0);
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

static void the_pictures_for_a_scaled_screen_keep_their_shape(void)
{
    enum { W = 1, B = 0 };
    static const DWORD s_adwSlant[16]  = { B,W,W,W, W,B,W,W, W,W,B,W, W,W,W,B };
    static const DWORD s_adwCorner[16] = { W,W,W,W, W,B,B,B, W,B,W,W, W,B,W,W };
    static const UINT s_anStrips[] = { BITMAPS, BITMAPSOLD, IDB_TOOLBAR, IDB_EXTRATOOLS };
    static const int s_acx[] = { 16, 20, 24, 32, 48, 64, 72 };
    HMODULE hExe = LoadLibraryExW(s_szExe, NULL, LOAD_LIBRARY_AS_DATAFILE);
    DWORD adwTo[72 * 72 + 1], adwMeaning[256];
    UINT i, j, k;
    STRIP strip = { 0 };

    CHECK(hExe != NULL);
    for (i = 0; i < ARRAYSIZE(s_anStrips); i++)
    {
        CHECK(StripRead(hExe, s_anStrips[i], &strip));
        if (strip.pPixels == NULL)
            break;
        StripTones(&strip, 0, 0, 16, 15);
        StripTones(&strip, strip.cx - 8, 0, 16, 15);        /* not all of it is there: nothing happens */
        StripColours(strip.adwColours, adwMeaning);

        /* In each size it has the same colour on the whole, and nothing is written behind it. */
        for (j = 0; j < ARRAYSIZE(s_acx); j++)
        {
            DWORD cPixels = (DWORD)(s_acx[j] * s_acx[j]), dwSmall = 0, dwLarge = 0;

            adwTo[cPixels] = 0x12345678;
            CHECK(EnlargeCell(strip.pPixels, strip.cx, 16, 15, adwMeaning, adwTo, s_acx[j], s_acx[j], s_acx[j]));
            CHECK(adwTo[cPixels] == 0x12345678);
            for (k = 0; k < 16 * 15; k++)
                dwSmall += adwMeaning[strip.pPixels[k / 16 * strip.cx + k % 16]] >> 8 & 255;
            for (k = 0; k < cPixels; k++)
                dwLarge += adwTo[k] >> 8 & 255;
            CHECK(abs((int)(dwSmall / (16 * 15)) - (int)(dwLarge / cPixels)) < 12);
        }
        LocalFree(strip.pPixels);
        strip.pPixels = NULL;
    }
    CHECK(!StripRead(hExe, 9999, &strip));
    if (hExe != NULL)
        FreeLibrary(hExe);

    /* In its own size a picture is what it was. */
    CHECK(EnlargeCell(s_adwSlant, 4, 4, 4, NULL, adwTo, 4, 4, 4) && memcmp(adwTo, s_adwSlant, sizeof(s_adwSlant)) == 0);

    /* A slanting line is filled where its steps were, and a right angle stays one. */
    CHECK(EnlargeCell(s_adwSlant, 4, 4, 4, NULL, adwTo, 8, 8, 8));
    CHECK(adwTo[3 * 8 + 4] == B && adwTo[4 * 8 + 3] == B && adwTo[1 * 8 + 6] == W);
    CHECK(EnlargeCell(s_adwCorner, 4, 4, 4, NULL, adwTo, 8, 8, 8));
    CHECK(adwTo[2 * 8 + 2] == B && adwTo[1 * 8 + 1] == W && adwTo[4 * 8 + 4] == W);
    CHECK(!EnlargeCell(s_adwSlant, 4, 4, 4, NULL, adwTo, 8, 0, 8));
}

/* Ends the one process this program started. */
static void Stop(void)
{
    if (s_pi.hProcess != NULL)
    {
        PostMessageW(s_hwndFrame, WM_CLOSE, 0, 0);
        if (WaitForSingleObject(s_pi.hProcess, 5000) != WAIT_OBJECT_0)
        {
            printf("  File Manager did not close by itself\n");
            s_cFailed++;
            TerminateProcess(s_pi.hProcess, 1);
            WaitForSingleObject(s_pi.hProcess, 2000);
        }
    }
    if (s_szRoot[0] != L'\0')
        RemoveTree(s_szRoot);
}

static BOOL IsMine(const char *pszName, BOOL fAfter)
{
    static int s_iPartOfLast;
    int iTest = s_iTest++;

    if (s_cTests == 0)
        return FALSE;
    if (!fAfter)
        s_iPartOfLast = iTest * s_cParts / s_cTests;
    if (s_iPartOfLast != s_iPart - 1)
        return FALSE;
    return s_pszOnly == NULL || strstr(pszName, s_pszOnly) != NULL;
}

#define RUN_IF(fMine, fn) do { int cBefore = s_cFailed; if (!(fMine)) break; fn(); \
    printf("%s %s\n", s_cFailed == cBefore ? "ok  " : "FAIL", #fn); } while (0)
#define RUN(fn)     RUN_IF(IsMine(#fn, FALSE), fn)

/* It begins where the one before it has left the keyboard, and so is in the same part. */
#define AFTER(fn)   RUN_IF(IsMine(#fn, TRUE), fn)

static void RunAll(void)
{
    /* Those with a server take long, and each has a File Manager of its own: they are spread over the parts. */
    RUN(nothing_is_asked_of_the_runtime_that_windows_xp_lacks);
    RUN(the_keyboard_begins_in_the_list_of_files);
    RUN(every_line_of_the_file_list_has_a_name);
    RUN(every_line_says_how_many_there_are);
    RUN(with_details_the_size_is_told);
    RUN(the_columns_are_gone_through_and_arranged_only_on_purpose);
    RUN(files_and_folders_go_to_a_webdav_server);
    RUN(a_folder_on_the_web_opens_in_the_network_window);
    RUN(every_line_of_the_tree_has_a_name_and_is_a_tree_item);
    RUN(right_arrow_opens_a_folder_and_left_arrow_closes_it);
    AFTER(a_closed_folder_says_that_it_can_be_opened);
    AFTER(opening_and_closing_a_folder_is_told_once);
    RUN(tab_goes_round_and_every_stop_has_a_name);
    RUN(the_line_come_to_in_the_list_of_files_is_told_and_chosen);
    RUN(an_upload_goes_on_when_the_window_is_closed);
    RUN(two_folders_of_a_server_and_this_pc);
    RUN(a_capital_letter_chooses_one_file_only);
    RUN(enter_in_the_tree_goes_to_the_files_of_the_folder);
    RUN(the_arrows_on_the_drive_bar_say_each_drive);
    RUN(each_drive_says_its_label);
    RUN(enter_on_a_drive_goes_to_its_files);
    RUN(the_network_drive_dialog_is_in_the_disk_menu);
    RUN(every_button_of_the_preferences_has_a_name);
    RUN(f3_can_leave_the_places_to_the_screen_reader);
    RUN(an_ftp_server_opens_and_its_files_can_be_saved);
    RUN(saving_the_settings_keeps_the_drives_of_go_to);
    RUN(go_to_reads_the_folders_when_it_is_first_needed);
    RUN(the_drives_of_go_to_can_be_chosen);
    RUN(partial_details_can_be_left_again);
    RUN(alt_d_goes_to_an_address_bar_that_is_there_when_it_is_wanted);
    RUN(split_is_a_slider_and_the_window_follows);
    RUN(all_keys_are_listed_and_help_never_fails);
    RUN(ctrl_i_sorts_by_size_and_tab_does_not);
    RUN(a_folder_that_is_not_there_is_told_and_not_started);
    RUN(the_menu_of_a_file_has_open_with_and_all_that_windows_offers);
    RUN(a_folder_inside_a_hidden_one_opens);
    RUN(it_can_start_at_the_drives);
    RUN(it_can_start_in_a_chosen_folder);
    RUN(a_program_shows_a_file_in_its_folder);
    RUN(ctrl_w_closes_the_windows_and_then_file_manager);
    RUN(the_network_window_goes_in_and_back_and_keeps_places);
    RUN(devices_on_the_network_are_shown_if_wanted);
    RUN(a_password_goes_only_to_its_own_server);
    RUN(a_webdav_folder_opens_in_the_network_window);
    RUN(a_new_window_tells_only_the_line_it_begins_on);
    RUN(deleting_for_good_asks_once);
    RUN(one_place_has_one_window);
    RUN(a_shortcut_to_a_folder_opens_as_that_folder);
    RUN(a_double_click_in_the_tree_opens_and_closes_the_folder);
    RUN(the_labels_are_there_from_the_start);
    RUN(each_folder_keeps_the_order_it_was_sorted_in);
    RUN(files_can_come_before_folders);
    RUN(deleting_for_good_says_so);
    RUN(ctrl_space_marks_and_enter_opens_all);
    RUN(one_by_one_it_is_said_first_what_is_chosen);
    RUN(back_is_where_one_was_and_up_is_above);
    RUN(two_folders_side_by_side_copy_into_each_other);
    RUN(the_menu_of_the_desktop_comes_up_alone_and_goes);
    RUN(the_pictures_for_a_scaled_screen_keep_their_shape);
}

int main(void)
{
    WCHAR szWork[MAX_PATH] = L"";
    int cArgs, i;
    WCHAR **ppszArgs = CommandLineToArgvW(GetCommandLineW(), &cArgs);

    for (i = 1; i < cArgs; i++)
    {
        if (lstrcmpW(ppszArgs[i], L"--show") == 0)
            s_fShow = TRUE;
        else if (lstrcmpW(ppszArgs[i], L"--seen") == 0)
            s_fSeen = TRUE;
        else if (i + 1 < cArgs && lstrcmpW(ppszArgs[i], L"--only") == 0)
        {
            WideCharToMultiByte(CP_ACP, 0, ppszArgs[++i], -1, s_szOnly, sizeof(s_szOnly) - 1, NULL, NULL);
            s_pszOnly = s_szOnly;
        }
        else if (i + 2 < cArgs && lstrcmpW(ppszArgs[i], L"--part") == 0)
        {
            s_iPart = StrToIntW(ppszArgs[++i]);
            s_cParts = StrToIntW(ppszArgs[++i]);
        }
        else if (i + 1 < cArgs && lstrcmpW(ppszArgs[i], L"--exe") == 0)
            GetFullPathNameW(ppszArgs[++i], MAX_PATH, s_szExe, NULL);
        else if (i + 1 < cArgs && lstrcmpW(ppszArgs[i], L"--work") == 0)
            GetFullPathNameW(ppszArgs[++i], MAX_PATH, szWork, NULL);
    }

    if (s_szExe[0] == L'\0' || szWork[0] == L'\0' || s_iPart < 1 || s_iPart > s_cParts)
    {
        printf("usage: winfile_tests --exe winfile.exe --work FOLDER [--show] [--seen] [--part N M]\n");
        return 2;
    }

    setvbuf(stdout, NULL, _IONBF, 0);
    if (IsInHiddenFolder(szWork))
    {
        printf("The work folder is hidden, or lies in a hidden folder, and File Manager does not\n"
            "show those. Give another one with --work.\n");
        return 2;
    }

    if (!Start(szWork))
    {
        printf("File Manager could not be started for the tests\n");
        Stop();
        return 2;
    }
    CoInitialize(NULL);

    RunAll();
    s_cTests = s_iTest;
    s_iTest = 0;
    RunAll();

    Stop();
    printf("%d checks, %d failed\n", s_cChecks, s_cFailed);
    return s_cFailed != 0;
}
