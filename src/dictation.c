/*
 * DICTATION.C
 *   Windows+H without Explorer.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "dictation.h"
#include "appwatch.h"
#include "apphost.h"
#include "sysint.h"
#include "util.h"
#include "volumebox.h"
#include "winrt.h"

#define POLL_MS         100
#define START_MS        8000        /* the most until it listens */
#define KEEP_MS         300000      /* the host stays this long after it */
#define PAUSE_MS        3000        /* the user may only have taken a breath */
#define STOP_MS         2000        /* what was said last is still written */

static const WCHAR c_szClass[] = L"WindowsUdk.UI.Input.Dictation.DictationManager";

static const GUID c_iidFactory =
    { 0x65690D10, 0x5CD7, 0x5726, { 0xBC, 0xA3, 0x3D, 0x67, 0xD8, 0x9D, 0x77, 0xC3 } };

static const GUID c_iidManager =
    { 0x6747A32B, 0x216E, 0x5B14, { 0x8E, 0x29, 0x2D, 0x80, 0x51, 0xDE, 0xFE, 0xE0 } };

/* By their places in the interfaces. */
enum {
    FACTORY_CREATE          = 6,
    MANAGER_START           = 6,
    MANAGER_STOP            = 7,
    MANAGER_CHECKSETTINGS   = 9,
    MANAGER_STATUS          = 12,
    MANAGER_STATE           = 13
};

/* What Windows says of itself. */
enum { STATE_DISABLED, STATE_IDLE, STATE_LISTENING, STATE_THINKING };

/* Its troubles, by its numbers. The others are none: 0 is all well, 8 and 11 are about a language it is looking for. */
static const struct {
    UINT uStatus;
    int  nWhat;
} c_aTroubles[] = {
    { 1,  DICTATION_FAILED },
    { 2,  DICTATION_NOCONNECTION },
    { 3,  DICTATION_NOMICROPHONE },
    { 4,  DICTATION_NOMICROPHONE },
    { 5,  DICTATION_FAILED },
    { 6,  DICTATION_NOTEXTFIELD },
    { 7,  DICTATION_NOTALLOWED },
    { 9,  DICTATION_NOLANGUAGE },
    { 10, DICTATION_NOLANGUAGE },
    { 12, DICTATION_MICROPHONEOFF },
};

typedef struct QUEUEOPTIONS {
    DWORD cbSize;
    int   nThread;
    int   nApartment;
} QUEUEOPTIONS;

typedef HRESULT (WINAPI *PFNCREATEQUEUE)(QUEUEOPTIONS options, void **ppController);
typedef int     (WINAPI *PFNLCIDTONAME)(LCID lcid, WCHAR *pszOut, int cchOut, DWORD dwFlags);

static LONG   s_fOn;                /* the thread is there */
static HANDLE s_hStop;

/* ---- The thread that listens ---- */

/* The class works only on a thread with a queue of this kind. */
static void *MakeQueue(void)
{
    HMODULE hmod = LoadLibraryW(L"CoreMessaging.dll");
    PFNCREATEQUEUE pfnCreate = hmod != NULL ?
        (PFNCREATEQUEUE)(void *)GetProcAddress(hmod, "CreateDispatcherQueueController") : NULL;
    QUEUEOPTIONS options;
    void *pvController = NULL;

    options.cbSize = sizeof(options);
    options.nThread = 2;        /* this one */
    options.nApartment = 0;     /* as it is */
    if (pfnCreate == NULL || FAILED(pfnCreate(options, &pvController)))
        return NULL;
    return pvController;
}

/* The language the user types in. */
static void GetLanguage(WCHAR *pszOut, UINT cchOut)
{
    PFNLCIDTONAME pfnToName = (PFNLCIDTONAME)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LCIDToLocaleName");
    HKL hkl = GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), NULL));

    if (pfnToName == NULL || pfnToName(MAKELCID(LOWORD((DWORD_PTR)hkl), SORT_DEFAULT), pszOut, (int)cchOut, 0) == 0)
        Str_Copy(pszOut, cchOut, L"en-US");
}

/* Lets the queue work for a moment. TRUE if the user has asked for the end. */
static BOOL Pump(DWORD dwMost)
{
    BOOL fStop = MsgWaitForMultipleObjects(1, &s_hStop, FALSE, dwMost, QS_ALLINPUT) == WAIT_OBJECT_0;
    MSG msg;

    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return fStop;
}

static int FindTrouble(UINT uStatus)
{
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aTroubles); i++)
    {
        if (c_aTroubles[i].uStatus == uStatus)
            return c_aTroubles[i].nWhat;
    }

    return -1;
}

static void Tell(int nWhat)
{
    PostMessageW(g_hwndFrame, WM_DICTATION, (WPARAM)nWhat, 0);
}

/* Until the user stops it, or Windows does. Returns what to tell at the end. */
static int Listen(void *pvManager)
{
    DWORD dwLast = GetTickCount();      /* when it listened last, or was told to */
    BOOL fHeard = FALSE;
    UINT uState;
    int nTrouble;

    if (!WinRT_Call(pvManager, MANAGER_START))
        return DICTATION_FAILED;

    while (!Pump(POLL_MS))
    {
        nTrouble = FindTrouble(WinRT_GetNumber(pvManager, MANAGER_STATUS));
        if (nTrouble >= 0)
            return nTrouble;

        uState = WinRT_GetNumber(pvManager, MANAGER_STATE);
        if (uState >= STATE_LISTENING)
        {
            if (!fHeard)
                Tell(DICTATION_LISTENING);
            fHeard = TRUE;
            dwLast = GetTickCount();
        }
        else if (GetTickCount() - dwLast >= (DWORD)(fHeard ? PAUSE_MS : START_MS))
        {
            return fHeard ? DICTATION_STOPPED : DICTATION_FAILED;
        }
    }

    return DICTATION_STOPPED;
}

static DWORD WINAPI DictationThread(void *pv)
{
    WCHAR szLanguage[LOCALE_NAME_MAX_LENGTH];
    void *pvQueue = NULL;
    void *pvFactory;
    void *pvMade;
    void *pvManager;
    int nWhat = DICTATION_FAILED;
    DWORD dwBegan;

    UNREFERENCED_PARAMETER(pv);
    GetLanguage(szLanguage, ARRAYSIZE(szLanguage));

    /* What writes the words comes with it. */
    AppHost_Hold();

    if (WinRT_Begin(WINRT_ONETHREAD))
    {
        pvQueue = MakeQueue();
        pvFactory = pvQueue != NULL ? WinRT_GetFactory(c_szClass, &c_iidFactory) : NULL;
        pvMade = WinRT_GetByName(pvFactory, FACTORY_CREATE, szLanguage);

        /* The places below are those of this interface; another Windows may have another one. */
        pvManager = WinRT_Query(pvMade, &c_iidManager);
        WinRT_Release(pvMade);
        if (pvManager != NULL)
        {
            WinRT_Call(pvManager, MANAGER_CHECKSETTINGS);
            nWhat = Listen(pvManager);

            /* In any case, or the microphone might stay open. */
            WinRT_Call(pvManager, MANAGER_STOP);
            for (dwBegan = GetTickCount(); GetTickCount() - dwBegan < STOP_MS &&
                WinRT_GetNumber(pvManager, MANAGER_STATE) >= STATE_LISTENING; )
            {
                /* The event may still be set, and the wait would not wait. */
                ResetEvent(s_hStop);
                Pump(POLL_MS);
            }
        }

        WinRT_Release(pvManager);
        WinRT_Release(pvFactory);
        WinRT_Release(pvQueue);
        WinRT_End();
    }

    AppHost_LetGo(KEEP_MS);
    Tell(nWhat);
    InterlockedExchange(&s_fOn, FALSE);
    return 0;
}

/* ---- The key ---- */

/* Asked once: Windows does not get it while PMShell runs. */
static BOOL IsThere(void)
{
    static int s_nThere = -1;
    void *pvFactory = NULL;

    if (s_nThere < 0 && WinRT_Begin(WINRT_ONETHREAD))
    {
        pvFactory = WinRT_GetFactory(c_szClass, &c_iidFactory);
        s_nThere = pvFactory != NULL;
        WinRT_Release(pvFactory);
        WinRT_End();
    }

    return s_nThere > 0;
}

BOOL Dictation_Toggle(void)
{
    HANDLE hThread;

    if (!IsThere())
        return FALSE;

    if (s_hStop == NULL)
        s_hStop = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (s_hStop == NULL)
        return FALSE;

    if (InterlockedExchange(&s_fOn, TRUE))
    {
        SetEvent(s_hStop);
        return TRUE;
    }

    if (AppHost_GetState() != APPHOST_UP)
        VolumeBox_ShowWords(Str_Load(IDS_DICTATION), Str_Load(IDS_ONEMOMENT));

    ResetEvent(s_hStop);
    hThread = CreateThread(NULL, 0, DictationThread, NULL, 0, NULL);
    if (hThread == NULL)
    {
        InterlockedExchange(&s_fOn, FALSE);
        return FALSE;
    }

    CloseHandle(hThread);
    return TRUE;
}

/* What an older Windows has: Voice Access on 11, Speech Recognition from Vista to 10. */
void Dictation_OnKey(void)
{
    WCHAR szProgram[MAX_PATH];

    if (g_sysint.Dictate())
        return;

    if (GetSystemDirectoryW(szProgram, ARRAYSIZE(szProgram)) != 0 &&
        Path_Join(szProgram, ARRAYSIZE(szProgram), szProgram, L"VoiceAccess.exe") &&
        GetFileAttributesW(szProgram) != INVALID_FILE_ATTRIBUTES && g_sysint.StartCommand(szProgram))
        return;

    if (GetWindowsDirectoryW(szProgram, ARRAYSIZE(szProgram)) != 0 &&
        Path_Join(szProgram, ARRAYSIZE(szProgram), szProgram, L"Speech\\Common\\sapisvr.exe"))
    {
        PathQuoteSpacesW(szProgram);
        Str_Cat(szProgram, ARRAYSIZE(szProgram), L" -SpeechUX");
        if (g_sysint.StartCommand(szProgram))
            return;
    }

    Msg_Show(NULL, IDS_DICT_NONE, NULL, NULL, MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
}

/* ---- What the user gets to know ---- */

void Dictation_On(int nWhat)
{
    static const struct {
        int  nWhat;
        UINT idsWhy;
        const WCHAR *pszPage;       /* where it can be put right */
    } c_aWhy[] = {
        { DICTATION_FAILED,        IDS_DICT_FAILED,       NULL },
        { DICTATION_NOCONNECTION,  IDS_DICT_NOCONNECTION, NULL },
        { DICTATION_NOMICROPHONE,  IDS_DICT_NOMICROPHONE, L"ms-settings:sound" },
        { DICTATION_NOTEXTFIELD,   IDS_DICT_NOTEXTFIELD,  NULL },
        { DICTATION_NOTALLOWED,    IDS_DICT_NOTALLOWED,   L"ms-settings:privacy-speech" },
        { DICTATION_NOLANGUAGE,    IDS_DICT_NOLANGUAGE,   L"ms-settings:regionlanguage" },
        { DICTATION_MICROPHONEOFF, IDS_DICT_MICROPHONEOFF, L"ms-settings:privacy-microphone" },
    };
    UINT i;

    if (nWhat == DICTATION_LISTENING || nWhat == DICTATION_STOPPED)
    {
        VolumeBox_ShowWords(Str_Load(IDS_DICTATION),
            Str_Load(nWhat == DICTATION_LISTENING ? IDS_DICT_LISTENING : IDS_DICT_STOPPED));
        return;
    }

    for (i = 0; i < ARRAYSIZE(c_aWhy); i++)
    {
        if (c_aWhy[i].nWhat != nWhat)
            continue;

        if (c_aWhy[i].pszPage == NULL)
            Msg_Show(NULL, c_aWhy[i].idsWhy, NULL, NULL, MB_OK | MB_ICONEXCLAMATION | MB_SETFOREGROUND);
        else if (Msg_Show(NULL, c_aWhy[i].idsWhy, NULL, NULL, MB_OKCANCEL | MB_ICONEXCLAMATION | MB_SETFOREGROUND) == IDOK)
            AppWatch_Open(c_aWhy[i].pszPage);
        return;
    }
}
