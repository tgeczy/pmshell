/*
 * TOAST.C
 *   Reads the toasts Windows keeps, with its UserNotificationListener.
 *
 *   Windows does not tell a program like ours when a new one comes. But it
 *   keeps them in a database whose index file has a counter that goes up
 *   with every change. Reading that costs next to nothing, so it is looked
 *   at twice a second, and the toasts are asked for only when it moved.
 *
 *   But asking makes Windows write as well, on some computers tens of
 *   megabytes for one answer. So the counter is taken when that is over, or
 *   each answer would be the reason for the next question, day and night.
 *   It writes the same amount each time, though. If it was more, something
 *   may have come while the others were read, and they are read again.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "toast.h"
#include "notify.h"
#include "util.h"
#include "winrt.h"

#define LOOK_EVERY          500     /* milliseconds */
#define READ_EVERY          5000    /* where the counter cannot be read */
#define REST_MOST           30000   /* between two readings, if there is nothing new again and again */
#define SETTLE_TIMES        20      /* looks, until it is taken for something else that writes */
#define AGAIN_AFTER         1500
#define AGAIN_MOST          3
#define ANSWER_WITHIN       5000
#define STOP_WITHIN         2000

#define COUNTER_AT          8       /* in the index file, see SQLite's walformat.html */
#define TOASTS_MAX          1000    /* that are looked at; Windows keeps far fewer */

/* The functions we use, by their place; see winrt.h. */
enum {
    STATICS_CURRENT             = 6,
    LISTENER_REQUESTACCESS      = 6,
    LISTENER_GETACCESS          = 7,
    LISTENER_GETNOTIFICATIONS   = 10,
    USERNOTE_NOTIFICATION       = 6,
    USERNOTE_APPINFO            = 7,
    USERNOTE_ID                 = 8,
    NOTIFICATION_VISUAL         = 8,
    VISUAL_BINDINGS             = 8,
    VISUAL_GETBINDING           = 9,
    BINDING_GETTEXTS            = 11,
    TEXT_TEXT                   = 6,
    APPINFO_USERMODELID         = 7,
    APPINFO_DISPLAYINFO         = 8,
    DISPLAYINFO_NAME            = 6
};

enum { ACCESS_UNSPECIFIED, ACCESS_ALLOWED };
enum { KIND_TOAST = 1 };

static const GUID c_iidStatics =
    { 0xFF6123CF, 0x4386, 0x4AA3, { 0xB7, 0x3D, 0xB8, 0x04, 0xE5, 0xB6, 0x3B, 0x23 } };

static const WCHAR c_szListener[] = L"Windows.UI.Notifications.Management.UserNotificationListener";

/* ---- Reading ---- */

static HANDLE s_hThread;
static HANDLE s_hStop;     /* the thread has a handle of its own to it, and may end long after it was told */

static void *Connect(HANDLE hStop)
{
    void *pvStatics = WinRT_GetFactory(c_szListener, &c_iidStatics);
    void *pvListener = WinRT_Get(pvStatics, STATICS_CURRENT);
    void *pvOperation;

    WinRT_Release(pvStatics);

    if (pvListener != NULL && WinRT_GetNumber(pvListener, LISTENER_GETACCESS) == ACCESS_UNSPECIFIED)
    {
        pvOperation = WinRT_Get(pvListener, LISTENER_REQUESTACCESS);
        /* Windows may ask the user, who takes the time they need. */
        WinRT_Wait(pvOperation, INFINITE, hStop);
        WinRT_Release(pvOperation);
    }

    return pvListener;
}

/* The app's name is the title, as with a balloon the program is known by its icon. */
static void GetNote(void *pvUserNote, NOTE *pn)
{
    void *pvAppInfo = WinRT_Get(pvUserNote, USERNOTE_APPINFO);
    void *pvDisplay = WinRT_Get(pvAppInfo, APPINFO_DISPLAYINFO);
    void *pvNotification = WinRT_Get(pvUserNote, USERNOTE_NOTIFICATION);
    void *pvVisual = WinRT_Get(pvNotification, NOTIFICATION_VISUAL);
    void *pvBinding;
    void *pvBindings;
    void *pvTexts;
    void *pvText;
    UINT cTexts;
    UINT i;

    WinRT_AddString(pvAppInfo, APPINFO_USERMODELID, pn->szApp, ARRAYSIZE(pn->szApp));
    WinRT_AddString(pvDisplay, DISPLAYINFO_NAME, pn->szTitle, ARRAYSIZE(pn->szTitle));

    pvBinding = WinRT_GetByName(pvVisual, VISUAL_GETBINDING, L"ToastGeneric");

    /* Made the way of Windows 8, it goes by another name. */
    if (pvBinding == NULL)
    {
        pvBindings = WinRT_Get(pvVisual, VISUAL_BINDINGS);
        pvBinding = WinRT_GetByNumber(pvBindings, VECTOR_GETAT, 0);
        WinRT_Release(pvBindings);
    }

    pvTexts = WinRT_Get(pvBinding, BINDING_GETTEXTS);
    cTexts = WinRT_GetNumber(pvTexts, VECTOR_SIZE);
    for (i = 0; i < cTexts; i++)
    {
        if (pn->szText[0] != L'\0')
            Str_Cat(pn->szText, ARRAYSIZE(pn->szText), L"\n");
        pvText = WinRT_GetByNumber(pvTexts, VECTOR_GETAT, i);
        WinRT_AddString(pvText, TEXT_TEXT, pn->szText, ARRAYSIZE(pn->szText));
        WinRT_Release(pvText);
    }

    WinRT_Release(pvTexts);
    WinRT_Release(pvBinding);
    WinRT_Release(pvVisual);
    WinRT_Release(pvNotification);
    WinRT_Release(pvDisplay);
    WinRT_Release(pvAppInfo);
}

/* FALSE if it could not be sent. */
static BOOL Send(void *pvUserNote)
{
    NOTE *pn = Mem_Alloc(sizeof(*pn));

    BOOL fNothing;

    if (pn == NULL)
        return FALSE;

    ZeroMemory(pn, sizeof(*pn));
    GetNote(pvUserNote, pn);

    fNothing = pn->szText[0] == L'\0';
    if (!fNothing && PostMessageW(g_hwndFrame, WM_TOAST, 0, (LPARAM)pn))
        return TRUE;

    Mem_Free(pn);
    return fNothing;
}

/* The toasts there were the last time, by Windows' number for them. */
typedef struct SEEN {
    UINT *puIds;
    UINT  cIds;
    BOOL  fPrimed;
    BOOL  fNew;         /* the last reading had something that was not there before */
} SEEN;

static BOOL WasSeen(const SEEN *ps, UINT uId)
{
    UINT i;

    for (i = 0; i < ps->cIds; i++)
    {
        if (ps->puIds[i] == uId)
            return TRUE;
    }

    return FALSE;
}

/* Sends what was not there the last time. The first time that is nothing. FALSE if it has to be done again. */
static BOOL Read(void *pvListener, SEEN *ps, HANDLE hStop)
{
    void *pvOperation;
    void *pvVector;
    void *pvUserNote;
    UINT *puIds;
    UINT cToasts;
    UINT cKept = 0;
    UINT i;
    BOOL fAll = TRUE;
    UINT uId;

    pvOperation = WinRT_GetByNumber(pvListener, LISTENER_GETNOTIFICATIONS, KIND_TOAST);
    pvVector = WinRT_GetAnswer(pvOperation, ANSWER_WITHIN, hStop);
    WinRT_Release(pvOperation);
    if (pvVector == NULL)
        return FALSE;

    ps->fNew = FALSE;
    cToasts = min(WinRT_GetNumber(pvVector, VECTOR_SIZE), TOASTS_MAX);
    puIds = Mem_Alloc((cToasts + 1) * sizeof(*puIds));
    if (puIds != NULL)
    {
        for (i = 0; i < cToasts; i++)
        {
            pvUserNote = WinRT_GetByNumber(pvVector, VECTOR_GETAT, i);
            uId = WinRT_GetNumber(pvUserNote, USERNOTE_ID);
            ps->fNew |= !WasSeen(ps, uId);

            /* One that could not be sent is new the next time too. */
            if (ps->fPrimed && pvUserNote != NULL && !WasSeen(ps, uId) && !Send(pvUserNote))
                fAll = FALSE;
            else
                puIds[cKept++] = uId;
            WinRT_Release(pvUserNote);
        }

        if (ps->puIds != NULL)
            Mem_Free(ps->puIds);
        ps->puIds = puIds;
        ps->cIds = cKept;
        ps->fPrimed = TRUE;
    }

    WinRT_Release(pvVector);
    return puIds != NULL && fAll;
}

/* The counter of the database; FALSE if it cannot be read. */
static BOOL GetCounter(DWORD *pdwCounter)
{
    WCHAR szFile[MAX_PATH];
    HANDLE hFile;
    DWORD cbRead = 0;
    BOOL fRead;

    ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\Microsoft\\Windows\\Notifications\\wpndatabase.db-shm",
        szFile, ARRAYSIZE(szFile));
    hFile = CreateFileW(szFile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, 0, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return FALSE;

    SetFilePointer(hFile, COUNTER_AT, NULL, FILE_BEGIN);
    fRead = ReadFile(hFile, pdwCounter, sizeof(*pdwCounter), &cbRead, NULL) && cbRead == sizeof(*pdwCounter);
    CloseHandle(hFile);
    return fRead;
}

/* Waits until nothing is written any more. TRUE if something still was. */
static BOOL Settle(HANDLE hStop, DWORD *pdwCounter)
{
    DWORD dwBefore;
    UINT i;

    for (i = 0; i < SETTLE_TIMES; i++)
    {
        dwBefore = *pdwCounter;
        if (WaitForSingleObject(hStop, LOOK_EVERY) != WAIT_TIMEOUT || !GetCounter(pdwCounter) ||
            *pdwCounter == dwBefore)
            break;
    }

    return i > 0;
}

static void ReadUntilStopped(void *pvListener, HANDLE hStop)
{
    DWORD dwCounter = 0;
    DWORD dwLast = 0;       /* the counter after the last reading */
    DWORD dwWrote = 0;      /* how far that reading moved it */
    DWORD dwRead = 0;
    DWORD dwRest = 0;
    DWORD dwSince;
    UINT cAgain = 0;
    BOOL fCounter;
    BOOL fRead = FALSE;
    BOOL fAgain = FALSE;    /* one may have come during the last reading */
    SEEN seen;

    ZeroMemory(&seen, sizeof(seen));
    do
    {
        fCounter = GetCounter(&dwCounter);
        dwSince = GetTickCount() - dwRead;
        if (!seen.fPrimed || (fCounter && fRead && dwCounter != dwLast && dwSince >= dwRest) ||
            (fAgain && dwSince >= max(dwRest, AGAIN_AFTER)) ||
            (!(fCounter && fRead) && dwSince >= max(dwRest, READ_EVERY)))
        {
            fRead = Read(pvListener, &seen, hStop) && fCounter && GetCounter(&dwLast);
            fAgain = fRead && dwLast - dwCounter != dwWrote;
            dwWrote = dwLast - dwCounter;
            fAgain |= fRead && Settle(hStop, &dwLast);

            cAgain = seen.fNew ? 0 : cAgain + 1;
            fAgain = seen.fNew || (fAgain && cAgain < AGAIN_MOST);
            dwRest = seen.fNew ? 0 : min(max(dwRest * 2, LOOK_EVERY), REST_MOST);
            dwRead = GetTickCount();
        }
        else if (dwSince >= REST_MOST)
        {
            cAgain = 0;     /* it has been quiet */
            dwRest = 0;
        }
    } while (WaitForSingleObject(hStop, LOOK_EVERY) == WAIT_TIMEOUT);

    if (seen.puIds != NULL)
        Mem_Free(seen.puIds);
}

static void Watch(HANDLE hStop)
{
    void *pvListener;

    if (!WinRT_Begin(WINRT_ANYTHREAD))
        return;

    pvListener = Connect(hStop);
    if (pvListener != NULL && WinRT_GetNumber(pvListener, LISTENER_GETACCESS) == ACCESS_ALLOWED)
        ReadUntilStopped(pvListener, hStop);

    WinRT_Release(pvListener);
    WinRT_End();
}

static DWORD WINAPI WatchThread(void *pv)
{
    Watch((HANDLE)pv);
    CloseHandle((HANDLE)pv);
    return 0;
}

static BOOL Start(void)
{
    HANDLE hThreadsOwn;
    DWORD idThread;

    s_hStop = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (s_hStop == NULL)
        return FALSE;

    if (DuplicateHandle(GetCurrentProcess(), s_hStop, GetCurrentProcess(), &hThreadsOwn, 0, FALSE, DUPLICATE_SAME_ACCESS))
    {
        s_hThread = CreateThread(NULL, 0, WatchThread, hThreadsOwn, 0, &idThread);
        if (s_hThread == NULL)
            CloseHandle(hThreadsOwn);
    }

    if (s_hThread == NULL)
        CloseHandle(s_hStop);
    return s_hThread != NULL;
}

static void Forget(void)
{
    CloseHandle(s_hThread);
    CloseHandle(s_hStop);
    s_hThread = NULL;
}

BOOL Toast_Watch(BOOL fWatch)
{
    BOOL fEnded;

    /* It ended by itself: Windows would not let it. Now it is tried again. */
    if (s_hThread != NULL && WaitForSingleObject(s_hThread, 0) == WAIT_OBJECT_0)
        Forget();

    if (fWatch == (s_hThread != NULL))
        return TRUE;

    if (fWatch)
        return Start();

    /* If Windows keeps it waiting, it ends when that is over, and another can begin meanwhile. */
    SetEvent(s_hStop);
    fEnded = WaitForSingleObject(s_hThread, STOP_WITHIN) == WAIT_OBJECT_0;
    Forget();
    return fEnded;
}
