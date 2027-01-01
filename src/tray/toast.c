/*
 * TOAST.C
 *   Finds out that a new toast has come, and reads it.
 *
 *   Windows does not tell a program like ours when a new one comes. But it
 *   keeps them in a database whose index file has a counter that goes up
 *   with every change. Reading that costs next to nothing, so it is looked
 *   at twice a second, and the toasts are read only when it moved, from the
 *   database itself, see toastdb.h.
 *
 *   Where that cannot be read Windows is asked, with its
 *   UserNotificationListener. But asking makes it write as well, on some
 *   computers tens of megabytes for one answer. So the counter is taken when
 *   that is over, or each answer would be the reason for the next question,
 *   day and night. It writes the same amount each time, though. If it was
 *   more, something may have come while the others were read, and they are
 *   read again.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "toast.h"
#include "appprops.h"
#include "notify.h"
#include "toastact.h"
#include "toastdb.h"
#include "util.h"
#include "winrt.h"
#include "parcel.h"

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
#define FAILURES_MOST       10      /* readings of the database, until Windows is asked instead */

/* The functions we use, by their place; see winrt.h. */
enum {
    STATICS_CURRENT             = 6,
    LISTENER_REQUESTACCESS      = 6,
    LISTENER_GETACCESS          = 7,
    LISTENER_GETNOTIFICATIONS   = 10,
    LISTENER_REMOVE             = 13,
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

/* One without a word is nothing to show. FALSE if it could not be sent. */
static BOOL Post(NOTE *pn)
{
    BOOL fNothing = pn->szText[0] == L'\0';

    if (!fNothing && Parcel_Post(g_hwndFrame, WM_TOAST, 0, pn))
        return TRUE;

    Mem_Free(pn);
    return fNothing;
}

/* What was read: the rows of the database, or what Windows answered. */
typedef struct TOASTLIST {
    TOASTROW *pRows;
    void     *pvVector;
    UINT      cToasts;
} TOASTLIST;

static UINT GetId(const TOASTLIST *pl, UINT i)
{
    void *pvUserNote;
    UINT uId;

    if (pl->pRows != NULL)
        return pl->pRows[i].uId;

    pvUserNote = WinRT_GetByNumber(pl->pvVector, VECTOR_GETAT, i);
    uId = WinRT_GetNumber(pvUserNote, USERNOTE_ID);
    WinRT_Release(pvUserNote);
    return uId;
}

static void GetFromDb(const TOASTROW *pRow, NOTE *pn)
{
    TOAST *pt = Mem_Alloc(sizeof(*pt));

    Str_Copy(pn->szApp, ARRAYSIZE(pn->szApp), pRow->szApp);
    AppProps_GetName(pRow->szApp, pn->szTitle, ARRAYSIZE(pn->szTitle));
    if (pt != NULL && ToastAct_Get(pRow->szApp, pRow->uId, pt))
    {
        Str_Copy(pn->szText, ARRAYSIZE(pn->szText), pt->szText);
        Str_Copy(pn->szSound, ARRAYSIZE(pn->szSound), pt->szSound);
        if (pt->fSilent)
            pn->dwFlags |= NIIF_NOSOUND;
        pn->cButtons = pt->cButtons;
        pn->idToast = pRow->uId;
    }
    Mem_Free(pt);
}

static BOOL Send(const TOASTLIST *pl, UINT i)
{
    NOTE *pn = Mem_Alloc(sizeof(*pn));
    void *pvUserNote;

    if (pn == NULL)
        return FALSE;

    ZeroMemory(pn, sizeof(*pn));
    if (pl->pRows != NULL)
    {
        GetFromDb(&pl->pRows[i], pn);
    }
    else
    {
        pvUserNote = WinRT_GetByNumber(pl->pvVector, VECTOR_GETAT, i);
        GetNote(pvUserNote, pn);
        WinRT_Release(pvUserNote);
    }

    return Post(pn);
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
static BOOL SendNew(SEEN *ps, const TOASTLIST *pl)
{
    UINT *puIds = Mem_Alloc((pl->cToasts + 1) * sizeof(*puIds));
    BOOL fAll = TRUE;
    UINT cKept = 0;
    UINT uId;
    UINT i;

    if (puIds == NULL)
        return FALSE;

    ps->fNew = FALSE;
    for (i = 0; i < pl->cToasts; i++)
    {
        uId = GetId(pl, i);

        /* One that could not be sent is new the next time too. */
        if (!WasSeen(ps, uId))
        {
            ps->fNew = TRUE;
            if (ps->fPrimed && uId != 0 && !Send(pl, i))
            {
                fAll = FALSE;
                continue;
            }
        }
        puIds[cKept++] = uId;
    }

    if (ps->puIds != NULL)
        Mem_Free(ps->puIds);
    ps->puIds = puIds;
    ps->cIds = cKept;
    ps->fPrimed = TRUE;
    return fAll;
}

static BOOL AskForAll(void *pvListener, SEEN *ps, HANDLE hStop)
{
    void *pvOperation = WinRT_GetByNumber(pvListener, LISTENER_GETNOTIFICATIONS, KIND_TOAST);
    TOASTLIST list;
    BOOL fAll;

    ZeroMemory(&list, sizeof(list));
    list.pvVector = WinRT_GetAnswer(pvOperation, ANSWER_WITHIN, hStop);
    WinRT_Release(pvOperation);
    if (list.pvVector == NULL)
        return FALSE;

    list.cToasts = min(WinRT_GetNumber(list.pvVector, VECTOR_SIZE), TOASTS_MAX);
    fAll = SendNew(ps, &list);
    WinRT_Release(list.pvVector);
    return fAll;
}

/* *pfRead: whether the database could be read at all. */
static BOOL ReadAll(SEEN *ps, BOOL *pfRead)
{
    TOASTLIST list;
    BOOL fAll;

    ZeroMemory(&list, sizeof(list));
    list.pRows = ToastDb_List(&list.cToasts);
    *pfRead = list.pRows != NULL;
    if (!*pfRead)
        return FALSE;

    fAll = SendNew(ps, &list);
    Mem_Free(list.pRows);
    return fAll;
}

/* The counter of the database; FALSE if it cannot be read. */
static BOOL GetCounter(DWORD *pdwCounter)
{
    WCHAR szFile[MAX_PATH];
    HANDLE hFile;
    DWORD cbRead = 0;
    BOOL fRead;

    if (!Path_Expand(L"%LOCALAPPDATA%\\Microsoft\\Windows\\Notifications\\wpndatabase.db-shm", szFile, ARRAYSIZE(szFile)))
        return FALSE;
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

/* FALSE if the database cannot be read; what was seen until then is kept. */
static BOOL ReadUntilStopped(SEEN *ps, HANDLE hStop)
{
    DWORD dwCounter = 0;
    DWORD dwLast = 0;
    DWORD dwRead = 0;
    UINT cFailures = 0;
    BOOL fCounter;
    BOOL fAll = FALSE;
    BOOL fRead;

    do
    {
        /* Before the reading: what comes meanwhile moves it again. */
        fCounter = GetCounter(&dwCounter);

        if (!fAll || (fCounter ? dwCounter != dwLast : GetTickCount() - dwRead >= READ_EVERY))
        {
            fAll = ReadAll(ps, &fRead);
            dwRead = GetTickCount();
            dwLast = dwCounter;

            /* Where it was never read it will not be; else Windows may only be busy with it. */
            cFailures = fRead ? 0 : cFailures + 1;
            if (!fRead && (!ps->fPrimed || cFailures >= FAILURES_MOST))
                return FALSE;
        }
    } while (WaitForSingleObject(hStop, LOOK_EVERY) == WAIT_TIMEOUT);

    return TRUE;
}

static void AskUntilStopped(void *pvListener, SEEN *ps, HANDLE hStop)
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

    do
    {
        fCounter = GetCounter(&dwCounter);
        dwSince = GetTickCount() - dwRead;
        if (!ps->fPrimed || (fCounter && fRead && dwCounter != dwLast && dwSince >= dwRest) ||
            (fAgain && dwSince >= max(dwRest, AGAIN_AFTER)) ||
            (!(fCounter && fRead) && dwSince >= max(dwRest, READ_EVERY)))
        {
            fRead = AskForAll(pvListener, ps, hStop) && fCounter && GetCounter(&dwLast);
            fAgain = fRead && dwLast - dwCounter != dwWrote;
            dwWrote = dwLast - dwCounter;
            fAgain |= fRead && Settle(hStop, &dwLast);

            cAgain = ps->fNew ? 0 : cAgain + 1;
            fAgain = ps->fNew || (fAgain && cAgain < AGAIN_MOST);
            dwRest = ps->fNew ? 0 : min(max(dwRest * 2, LOOK_EVERY), REST_MOST);
            dwRead = GetTickCount();
        }
        else if (dwSince >= REST_MOST)
        {
            cAgain = 0;     /* it has been quiet */
            dwRest = 0;
        }
    } while (WaitForSingleObject(hStop, LOOK_EVERY) == WAIT_TIMEOUT);
}

static void Watch(HANDLE hStop)
{
    void *pvListener;
    SEEN seen;

    if (!WinRT_Begin(WINRT_ANYTHREAD))
        return;

    pvListener = Connect(hStop);
    if (pvListener != NULL && WinRT_GetNumber(pvListener, LISTENER_GETACCESS) == ACCESS_ALLOWED)
    {
        ZeroMemory(&seen, sizeof(seen));
        if (!ReadUntilStopped(&seen, hStop))
            AskUntilStopped(pvListener, &seen, hStop);
        Mem_Free(seen.puIds);
    }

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
