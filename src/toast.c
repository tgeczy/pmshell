/*
 * TOAST.C
 *   Reads the toasts Windows keeps, with its UserNotificationListener.
 *
 *   Windows does not tell a program like ours when a new one comes. But it
 *   keeps them in a database whose index file has a counter that goes up
 *   with every change. Reading that costs next to nothing, so it is looked
 *   at twice a second, and the toasts are asked for only when it moved.
 *
 *   The interfaces belong to the Windows Runtime. Not every compiler has
 *   them in its headers, so they are called by the place of the function
 *   in the interface, as Microsoft's SDK lists them.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "toast.h"
#include "notify.h"
#include "util.h"

#define LOOK_EVERY          500     /* milliseconds */
#define READ_EVERY          5000    /* where the counter cannot be read */
#define ANSWER_WITHIN       5000
#define STOP_WITHIN         2000

#define COUNTER_AT          8       /* in the index file, see SQLite's walformat.html */
#define TOASTS_MAX          1000    /* that are looked at; Windows keeps far fewer */

/* ---- Calling the Windows Runtime ---- */

typedef void *RTSTRING;

typedef struct RTOBJECT {
    void **ppfn;
} RTOBJECT;

typedef ULONG   (WINAPI *PFNRELEASE)(void *pThis);
typedef HRESULT (WINAPI *PFNQUERY)(void *pThis, const GUID *piid, void *pOut);
typedef HRESULT (WINAPI *PFNGET)(void *pThis, void *pOut);
typedef HRESULT (WINAPI *PFNGETBYNUMBER)(void *pThis, UINT u, void *pOut);
typedef HRESULT (WINAPI *PFNGETBYNAME)(void *pThis, RTSTRING hstr, void *pOut);

/* The functions we use, by their place. The first six are the same in every interface. */
enum {
    ALL_QUERYINTERFACE          = 0,
    ALL_RELEASE                 = 2,
    STATICS_CURRENT             = 6,
    LISTENER_REQUESTACCESS      = 6,
    LISTENER_GETACCESS          = 7,
    LISTENER_GETNOTIFICATIONS   = 10,
    ASYNCINFO_STATUS            = 7,
    OPERATION_GETRESULTS        = 8,
    VECTOR_GETAT                = 6,
    VECTOR_SIZE                 = 7,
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
enum { ASYNC_STARTED, ASYNC_COMPLETED };
enum { KIND_TOAST = 1 };

static const GUID c_iidStatics =
    { 0xFF6123CF, 0x4386, 0x4AA3, { 0xB7, 0x3D, 0xB8, 0x04, 0xE5, 0xB6, 0x3B, 0x23 } };
static const GUID c_iidAsyncInfo =
    { 0x00000036, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

static const WCHAR c_szListener[] = L"Windows.UI.Notifications.Management.UserNotificationListener";

typedef HRESULT      (WINAPI *PFNINITIALIZE)(int nType);
typedef void         (WINAPI *PFNUNINITIALIZE)(void);
typedef HRESULT      (WINAPI *PFNGETFACTORY)(RTSTRING hstrClass, const GUID *piid, void **ppv);
typedef HRESULT      (WINAPI *PFNCREATESTRING)(const WCHAR *psz, UINT cch, RTSTRING *phstr);
typedef HRESULT      (WINAPI *PFNDELETESTRING)(RTSTRING hstr);
typedef const WCHAR *(WINAPI *PFNGETBUFFER)(RTSTRING hstr, UINT *pcch);

/* Windows 8 and later have these. */
static PFNINITIALIZE   s_pfnInitialize;
static PFNUNINITIALIZE s_pfnUninitialize;
static PFNGETFACTORY   s_pfnGetFactory;
static PFNCREATESTRING s_pfnCreateString;
static PFNDELETESTRING s_pfnDeleteString;
static PFNGETBUFFER    s_pfnGetBuffer;

static BOOL LoadRuntime(void)
{
    HMODULE hmod = LoadLibraryW(L"combase.dll");

    if (hmod == NULL)
        return FALSE;

    s_pfnInitialize = (PFNINITIALIZE)(void *)GetProcAddress(hmod, "RoInitialize");
    s_pfnUninitialize = (PFNUNINITIALIZE)(void *)GetProcAddress(hmod, "RoUninitialize");
    s_pfnGetFactory = (PFNGETFACTORY)(void *)GetProcAddress(hmod, "RoGetActivationFactory");
    s_pfnCreateString = (PFNCREATESTRING)(void *)GetProcAddress(hmod, "WindowsCreateString");
    s_pfnDeleteString = (PFNDELETESTRING)(void *)GetProcAddress(hmod, "WindowsDeleteString");
    s_pfnGetBuffer = (PFNGETBUFFER)(void *)GetProcAddress(hmod, "WindowsGetStringRawBuffer");

    return s_pfnInitialize != NULL && s_pfnUninitialize != NULL && s_pfnGetFactory != NULL &&
        s_pfnCreateString != NULL && s_pfnDeleteString != NULL && s_pfnGetBuffer != NULL;
}

/* Each of these returns NULL if there is no such thing, and takes NULL for an answer to that. */

static void Release(void *pv)
{
    if (pv != NULL)
        ((PFNRELEASE)((RTOBJECT *)pv)->ppfn[ALL_RELEASE])(pv);
}

static void *GetThing(void *pv, int iFunction)
{
    void *pvOut = NULL;

    if (pv == NULL || FAILED(((PFNGET)((RTOBJECT *)pv)->ppfn[iFunction])(pv, &pvOut)))
        return NULL;
    return pvOut;
}

static void *GetAt(void *pvVector, UINT i)
{
    void *pvOut = NULL;

    if (pvVector == NULL ||
        FAILED(((PFNGETBYNUMBER)((RTOBJECT *)pvVector)->ppfn[VECTOR_GETAT])(pvVector, i, &pvOut)))
        return NULL;
    return pvOut;
}

static UINT GetNumber(void *pv, int iFunction)
{
    UINT u = 0;

    if (pv == NULL || FAILED(((PFNGET)((RTOBJECT *)pv)->ppfn[iFunction])(pv, &u)))
        return 0;
    return u;
}

/* Adds to what is in pszOut; FALSE if there was nothing to add. */
static BOOL AddString(void *pv, int iFunction, WCHAR *pszOut, UINT cchOut)
{
    RTSTRING hstr = GetThing(pv, iFunction);
    const WCHAR *psz;
    BOOL fAdded;

    /* An empty string is NULL here. */
    if (hstr == NULL)
        return FALSE;

    psz = s_pfnGetBuffer(hstr, NULL);
    fAdded = psz != NULL && psz[0] != L'\0';
    if (fAdded)
        Str_Cat(pszOut, cchOut, psz);

    s_pfnDeleteString(hstr);
    return fAdded;
}

/* ---- Reading ---- */

static HANDLE s_hThread;
static HANDLE s_hStop;

/* Waits for the answer to something asked for; FALSE if there is none, or no more time. */
static BOOL WaitForAnswer(void *pvOperation, DWORD dwMost)
{
    DWORD dwBegan = GetTickCount();
    void *pvInfo = NULL;
    UINT nStatus = ASYNC_STARTED;

    if (pvOperation == NULL ||
        FAILED(((PFNQUERY)((RTOBJECT *)pvOperation)->ppfn[ALL_QUERYINTERFACE])(pvOperation, &c_iidAsyncInfo, &pvInfo)))
        return FALSE;

    while ((nStatus = GetNumber(pvInfo, ASYNCINFO_STATUS)) == ASYNC_STARTED &&
        GetTickCount() - dwBegan < dwMost &&
        WaitForSingleObject(s_hStop, 10) == WAIT_TIMEOUT)
        ;

    Release(pvInfo);
    return nStatus == ASYNC_COMPLETED;
}

static void *Connect(void)
{
    RTSTRING hstrClass = NULL;
    void *pvStatics = NULL;
    void *pvListener;
    void *pvOperation;

    if (FAILED(s_pfnCreateString(c_szListener, ARRAYSIZE(c_szListener) - 1, &hstrClass)))
        return NULL;
    if (FAILED(s_pfnGetFactory(hstrClass, &c_iidStatics, &pvStatics)))
        pvStatics = NULL;
    s_pfnDeleteString(hstrClass);

    pvListener = GetThing(pvStatics, STATICS_CURRENT);
    Release(pvStatics);

    if (pvListener != NULL && GetNumber(pvListener, LISTENER_GETACCESS) == ACCESS_UNSPECIFIED)
    {
        pvOperation = GetThing(pvListener, LISTENER_REQUESTACCESS);
        /* Windows may ask the user, who takes the time they need. */
        WaitForAnswer(pvOperation, INFINITE);
        Release(pvOperation);
    }

    return pvListener;
}

/* The app's name is the title, as with a balloon the program is known by its icon. */
static void GetNote(void *pvUserNote, NOTE *pn)
{
    void *pvAppInfo = GetThing(pvUserNote, USERNOTE_APPINFO);
    void *pvDisplay = GetThing(pvAppInfo, APPINFO_DISPLAYINFO);
    void *pvNotification = GetThing(pvUserNote, USERNOTE_NOTIFICATION);
    void *pvVisual = GetThing(pvNotification, NOTIFICATION_VISUAL);
    void *pvBinding = NULL;
    void *pvBindings;
    void *pvTexts;
    void *pvText;
    RTSTRING hstr = NULL;
    UINT cTexts;
    UINT i;

    AddString(pvAppInfo, APPINFO_USERMODELID, pn->szApp, ARRAYSIZE(pn->szApp));
    AddString(pvDisplay, DISPLAYINFO_NAME, pn->szTitle, ARRAYSIZE(pn->szTitle));

    if (pvVisual != NULL && SUCCEEDED(s_pfnCreateString(L"ToastGeneric", 12, &hstr)))
    {
        if (FAILED(((PFNGETBYNAME)((RTOBJECT *)pvVisual)->ppfn[VISUAL_GETBINDING])(pvVisual, hstr, &pvBinding)))
            pvBinding = NULL;
        s_pfnDeleteString(hstr);
    }

    /* Made the way of Windows 8, it goes by another name. */
    if (pvBinding == NULL)
    {
        pvBindings = GetThing(pvVisual, VISUAL_BINDINGS);
        pvBinding = GetAt(pvBindings, 0);
        Release(pvBindings);
    }

    pvTexts = GetThing(pvBinding, BINDING_GETTEXTS);
    cTexts = GetNumber(pvTexts, VECTOR_SIZE);
    for (i = 0; i < cTexts; i++)
    {
        if (pn->szText[0] != L'\0')
            Str_Cat(pn->szText, ARRAYSIZE(pn->szText), L"\n");
        pvText = GetAt(pvTexts, i);
        AddString(pvText, TEXT_TEXT, pn->szText, ARRAYSIZE(pn->szText));
        Release(pvText);
    }

    Release(pvTexts);
    Release(pvBinding);
    Release(pvVisual);
    Release(pvNotification);
    Release(pvDisplay);
    Release(pvAppInfo);
}

static void Send(void *pvUserNote)
{
    NOTE *pn = Mem_Alloc(sizeof(*pn));

    if (pn == NULL)
        return;

    ZeroMemory(pn, sizeof(*pn));
    GetNote(pvUserNote, pn);

    if (pn->szText[0] == L'\0' || !PostMessageW(g_hwndFrame, WM_TOAST, 0, (LPARAM)pn))
        Mem_Free(pn);
}

/* The toasts there were the last time, by Windows' number for them. */
typedef struct SEEN {
    UINT *puIds;
    UINT  cIds;
    BOOL  fPrimed;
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

/* Sends what was not there the last time. The first time that is nothing. FALSE if Windows did not answer. */
static BOOL Read(void *pvListener, SEEN *ps)
{
    void *pvOperation = NULL;
    void *pvVector = NULL;
    void *pvUserNote;
    UINT *puIds;
    UINT cToasts;
    UINT i;

    if (FAILED(((PFNGETBYNUMBER)((RTOBJECT *)pvListener)->ppfn[LISTENER_GETNOTIFICATIONS])(pvListener, KIND_TOAST, &pvOperation)))
        return FALSE;
    if (WaitForAnswer(pvOperation, ANSWER_WITHIN))
        pvVector = GetThing(pvOperation, OPERATION_GETRESULTS);
    Release(pvOperation);
    if (pvVector == NULL)
        return FALSE;

    cToasts = min(GetNumber(pvVector, VECTOR_SIZE), TOASTS_MAX);
    puIds = Mem_Alloc((cToasts + 1) * sizeof(*puIds));
    if (puIds != NULL)
    {
        for (i = 0; i < cToasts; i++)
        {
            pvUserNote = GetAt(pvVector, i);
            puIds[i] = GetNumber(pvUserNote, USERNOTE_ID);
            if (ps->fPrimed && pvUserNote != NULL && !WasSeen(ps, puIds[i]))
                Send(pvUserNote);
            Release(pvUserNote);
        }

        if (ps->puIds != NULL)
            Mem_Free(ps->puIds);
        ps->puIds = puIds;
        ps->cIds = cToasts;
        ps->fPrimed = TRUE;
    }

    Release(pvVector);
    return puIds != NULL;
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

static void ReadUntilStopped(void *pvListener)
{
    DWORD dwCounter = 0;
    DWORD dwLast = 0;
    DWORD dwRead = 0;
    BOOL fRead = FALSE;
    SEEN seen;

    ZeroMemory(&seen, sizeof(seen));
    do
    {
        /* Before the reading: what comes meanwhile moves it again. */
        BOOL fCounter = GetCounter(&dwCounter);

        if (!seen.fPrimed || (fCounter && fRead ? dwCounter != dwLast : GetTickCount() - dwRead >= READ_EVERY))
        {
            fRead = Read(pvListener, &seen);
            dwRead = GetTickCount();
            dwLast = dwCounter;
        }
    } while (WaitForSingleObject(s_hStop, LOOK_EVERY) == WAIT_TIMEOUT);

    if (seen.puIds != NULL)
        Mem_Free(seen.puIds);
}

static DWORD WINAPI WatchThread(void *pv)
{
    void *pvListener;

    (void)pv;

    if (!LoadRuntime() || FAILED(s_pfnInitialize(1)))
        return 0;

    pvListener = Connect();
    if (pvListener != NULL && GetNumber(pvListener, LISTENER_GETACCESS) == ACCESS_ALLOWED)
        ReadUntilStopped(pvListener);

    Release(pvListener);
    s_pfnUninitialize();
    return 0;
}

BOOL Toast_Watch(BOOL fWatch)
{
    DWORD idThread;

    /* It ended by itself: Windows would not let it. Now it is tried again. */
    if (s_hThread != NULL && WaitForSingleObject(s_hThread, 0) == WAIT_OBJECT_0)
    {
        CloseHandle(s_hThread);
        s_hThread = NULL;
    }

    if (fWatch == (s_hThread != NULL))
        return TRUE;

    if (fWatch)
    {
        if (s_hStop == NULL)
            s_hStop = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (s_hStop == NULL)
            return FALSE;

        ResetEvent(s_hStop);
        s_hThread = CreateThread(NULL, 0, WatchThread, NULL, 0, &idThread);
        return s_hThread != NULL;
    }

    SetEvent(s_hStop);

    /* If Windows keeps it waiting, it is not waited for, and does not begin again. */
    if (WaitForSingleObject(s_hThread, STOP_WITHIN) == WAIT_TIMEOUT)
        return FALSE;

    CloseHandle(s_hThread);
    s_hThread = NULL;
    return TRUE;
}
