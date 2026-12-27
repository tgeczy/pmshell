/*
 * TEST_FOLDERTALK.C
 *   Other programs ask PMShell to open a folder, as they do on Windows XP.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include <ddeml.h>
#include "app.h"
#include "fixture.h"
#include "foldertalk.h"

#define SHARED  L", :508:2952, 1)]"

static void a_folder_opens_in_explorer(void)
{
    Fixture_Reset();
    CHECK(FolderTalk_Answer(L"[ViewFolder(\"C:\\Some, folder\"" SHARED));
    CHECK_STR(g_outside.szStarted, L"explorer.exe \"C:\\Some, folder\"");

    CHECK(FolderTalk_Answer(L"[ExploreFolder(\"C:\\\"" SHARED));
    CHECK_STR(g_outside.szStarted, L"explorer.exe /e,\"C:\\\"");

    CHECK(FolderTalk_Answer(L"[FindFolder(\"C:\\\", :508:2952)]"));
    CHECK_STR(g_outside.szStarted, L"explorer.exe ::{e17d4fc0-5564-11d1-83f2-00a0c90dc849}");
}

/* The Recycle Bin, Control Panel and the like come without a path. */
static void a_place_without_a_path_opens_by_its_name(void)
{
    Fixture_Reset();
    lstrcpyW(g_outside.szSharedName, L"::{645FF040-5081-101B-9F08-00AA002F954E}");
    CHECK(FolderTalk_Answer(L"[ViewFolder(\"\"" SHARED));
    CHECK_STR(g_outside.szStarted, L"explorer.exe \"::{645FF040-5081-101B-9F08-00AA002F954E}\"");

    /* Gone already: nothing is better than the wrong window. */
    g_outside.szSharedName[0] = L'\0';
    CHECK(!FolderTalk_Answer(L"[ViewFolder(\"\"" SHARED));
    CHECK_INT(g_outside.cStarted, 1);
}

static void what_is_not_a_folder_is_not_answered(void)
{
    static const WCHAR *const apsz[] = { L"", L"[]", L"[ViewFolder(", L"[ViewFolder(\"C:\\", L"[CreateGroup(\"A\")]" };
    WCHAR szLong[700];
    UINT i;

    Fixture_Reset();
    for (i = 0; i < ARRAYSIZE(apsz); i++)
        CHECK(!FolderTalk_Answer(apsz[i]));

    lstrcpyW(szLong, L"[ViewFolder(\"");
    for (i = lstrlenW(szLong); i < 600; i++)
        szLong[i] = L'a';
    lstrcpyW(szLong + 600, L"\"" SHARED);
    CHECK(!FolderTalk_Answer(szLong));
    CHECK_INT(g_outside.cStarted, 0);
}

static HDDEDATA CALLBACK AskProc(UINT uType, UINT uFmt, HCONV hConv, HSZ hsz1, HSZ hsz2, HDDEDATA hData,
    ULONG_PTR dwData1, ULONG_PTR dwData2)
{
    (void)uType; (void)uFmt; (void)hConv; (void)hsz1; (void)hsz2; (void)hData; (void)dwData1; (void)dwData2;
    return NULL;
}

/*
 * A new thread begins on the user's own desktop, where the real Explorer
 * answers, with real windows. So it moves to the tests' desktop first, and
 * asks nothing if it cannot.
 */
static BOOL IsHidden(HDESK hDesktop)
{
    WCHAR szName[64] = L"";

    return GetUserObjectInformationW(hDesktop, UOI_NAME, szName, sizeof(szName), NULL) &&
        szName[0] != L'\0' && lstrcmpiW(szName, L"Default") != 0;
}

typedef struct ASK { HDESK hDesktop; const WCHAR *pszTopic; const void *pvLine; DWORD cbLine; BOOL fDone; } ASK;

static DWORD WINAPI AskThread(void *pv)
{
    ASK *pAsk = (ASK *)pv;
    DWORD id = 0;
    HSZ hszService, hszTopic;
    HCONV hConv;

    if (!SetThreadDesktop(pAsk->hDesktop) || !IsHidden(GetThreadDesktop(GetCurrentThreadId())))
        return 0;

    if (DdeInitializeW(&id, AskProc, APPCMD_CLIENTONLY, 0) != DMLERR_NO_ERROR)
        return 0;

    hszService = DdeCreateStringHandleW(id, L"Folders", CP_WINUNICODE);
    hszTopic = DdeCreateStringHandleW(id, pAsk->pszTopic, CP_WINUNICODE);
    hConv = DdeConnect(id, hszService, hszTopic, NULL);
    if (hConv != NULL)
    {
        pAsk->fDone = DdeClientTransaction((LPBYTE)pAsk->pvLine, pAsk->cbLine, hConv, 0, 0, XTYP_EXECUTE, 3000, NULL) != NULL;
        DdeDisconnect(hConv);
    }
    DdeUninitialize(id);
    return 0;
}

/*
 * TRUE if somebody answered, and did it. pvLine is Unicode, or not. It is
 * asked from another thread, as another program would, while this one works.
 */
static BOOL Ask(const WCHAR *pszTopic, const void *pvLine, DWORD cbLine)
{
    ASK ask = { GetThreadDesktop(GetCurrentThreadId()), pszTopic, pvLine, cbLine, FALSE };
    HANDLE hThread = CreateThread(NULL, 0, AskThread, &ask, 0, NULL);
    MSG msg;

    while (MsgWaitForMultipleObjects(1, &hThread, FALSE, INFINITE, QS_ALLINPUT) != WAIT_OBJECT_0)
    {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
            App_ProcessMessage(&msg);
    }
    CloseHandle(hThread);
    return ask.fDone;
}

static void it_listens_only_while_it_has_the_shells_place(void)
{
    static const WCHAR c_szLine[] = L"[ViewFolder(\"C:\\One\"" SHARED;
    static const char c_achLine[] = "[ViewFolder(\"C:\\Two\", :508:2952, 1)]";

    /* "--show" runs the tests in front of the user. */
    if (!IsHidden(GetThreadDesktop(GetCurrentThreadId())))
        return;

    Fixture_Reset();
    CHECK(!Ask(L"AppProperties", c_szLine, sizeof(c_szLine)));

    FolderTalk_Listen(TRUE);
    FolderTalk_Listen(TRUE);
    CHECK(Ask(L"AppProperties", c_szLine, sizeof(c_szLine)));
    CHECK_STR(g_outside.szStarted, L"explorer.exe \"C:\\One\"");
    CHECK(Ask(L"AppProperties", c_achLine, sizeof(c_achLine)));
    CHECK_STR(g_outside.szStarted, L"explorer.exe \"C:\\Two\"");
    CHECK(!Ask(L"Something else", c_szLine, sizeof(c_szLine)));
    CHECK_INT(g_outside.cStarted, 2);

    FolderTalk_Listen(FALSE);
    CHECK(!Ask(L"AppProperties", c_szLine, sizeof(c_szLine)));
    CHECK_INT(g_outside.cStarted, 2);
}

void Tests_FolderTalk(void)
{
    Test_Suite("Opening folders for other programs");

    RUN(a_folder_opens_in_explorer);
    RUN(a_place_without_a_path_opens_by_its_name);
    RUN(what_is_not_a_folder_is_not_answered);
    RUN(it_listens_only_while_it_has_the_shells_place);
}
