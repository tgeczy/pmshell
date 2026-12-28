/*
 * DISKWATCH.C
 *   Waits for something in a few folders to change.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "diskwatch.h"

#define QUIET_MS    1000        /* an installation writes many files; it is told of once */
#define LONGEST_MS  10000       /* but not kept back for ever */
#define END_MS      2000
#define WHAT        (FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE)

typedef struct WATCH {
    WCHAR  szFolders[DISKWATCH_MAX][MAX_PATH];
    UINT   cFolders;
    UINT   cDeep;
    HANDLE hStop;
    HDESK  hDesk;
} WATCH;

static WATCH  s_watch;
static HANDLE s_hThread;

/* On the thread: a folder on a network that does not answer must hold nobody up. */
static DWORD WINAPI WatchThread(void *pv)
{
    HANDLE ah[DISKWATCH_MAX + 1];
    DWORD c = 1;
    DWORD dwWait;
    DWORD dwFirst = 0;
    BOOL fChanged = FALSE;
    UINT i;

    (void)pv;
    SetThreadDesktop(s_watch.hDesk);

    ah[0] = s_watch.hStop;
    for (i = 0; i < s_watch.cFolders; i++)
    {
        ah[c] = s_watch.szFolders[i][0] == L'\0' ? INVALID_HANDLE_VALUE :
            FindFirstChangeNotificationW(s_watch.szFolders[i], i < s_watch.cDeep, WHAT);
        if (ah[c] != INVALID_HANDLE_VALUE)
            c++;
    }

    for (;;)
    {
        dwWait = WaitForMultipleObjects(c, ah, FALSE, fChanged ? QUIET_MS : INFINITE);
        if (dwWait == WAIT_OBJECT_0 || dwWait == WAIT_FAILED)
            break;

        if (dwWait != WAIT_TIMEOUT)
        {
            if (!fChanged)
                dwFirst = GetTickCount();
            fChanged = TRUE;

            /* A folder that is gone tells of itself without an end. */
            if (!FindNextChangeNotification(ah[dwWait - WAIT_OBJECT_0]))
            {
                FindCloseChangeNotification(ah[dwWait - WAIT_OBJECT_0]);
                ah[dwWait - WAIT_OBJECT_0] = ah[--c];
            }
            if (GetTickCount() - dwFirst < LONGEST_MS)
                continue;
        }

        fChanged = FALSE;
        PostMessageW(g_hwndFrame, WM_DISKCHANGED, 0, 0);
    }

    while (c > 1)
        FindCloseChangeNotification(ah[--c]);
    return 0;
}

BOOL DiskWatch_Start(const WCHAR *const *ppszFolders, UINT cFolders, UINT cDeep)
{
    UINT i;

    if (s_hThread != NULL)
        return TRUE;

    s_watch.cFolders = min(cFolders, DISKWATCH_MAX);
    s_watch.cDeep = cDeep;
    s_watch.hDesk = GetThreadDesktop(GetCurrentThreadId());
    for (i = 0; i < s_watch.cFolders; i++)
        lstrcpynW(s_watch.szFolders[i], ppszFolders[i], MAX_PATH);

    s_watch.hStop = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (s_watch.hStop != NULL)
        s_hThread = CreateThread(NULL, 0, WatchThread, NULL, 0, NULL);

    return s_hThread != NULL;
}

void DiskWatch_Stop(void)
{
    if (s_hThread == NULL)
        return;

    SetEvent(s_watch.hStop);
    WaitForSingleObject(s_hThread, END_MS);
    CloseHandle(s_hThread);
    CloseHandle(s_watch.hStop);
    s_hThread = NULL;
}
