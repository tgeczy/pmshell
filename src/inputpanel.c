/*
 * INPUTPANEL.C
 *   Windows+period, Windows+V and the touch keyboard, without Explorer.
 *
 *   Microsoft has not written down how to ask for them. That the shell in
 *   the host answers, and by which interface, is known from RustyFiles.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "inputpanel.h"
#include "appwatch.h"
#include "apphost.h"
#include "sysint.h"
#include "util.h"
#include "volumebox.h"
#include "winrt.h"

#include <objbase.h>
#include <servprov.h>
#include <tlhelp32.h>

#define KEEP_MS         300000      /* the host stays this long after a panel: the next one opens at once */
#define POLL_MS         100
#define INPUT_MS        20000       /* the most until the program with the panels is there */
#define SETTLE_MS       1000
#define KEYBOARD_MS     3000

#ifndef SM_MAXIMUMTOUCHES
#define SM_MAXIMUMTOUCHES   95
#endif

static const WCHAR c_szInputHost[] = L"TextInputHost.exe";

static const CLSID c_clsidShell =
    { 0xC2F03A33, 0x21F5, 0x47FA, { 0xB4, 0xBB, 0x15, 0x63, 0x62, 0xA2, 0xF2, 0x39 } };
static const IID c_iidServiceProvider =
    { 0x6D5140C1, 0x7436, 0x11CE, { 0x80, 0x34, 0x00, 0xAA, 0x00, 0x60, 0x09, 0xFA } };
static const IID c_iidPanels =
    { 0x9516D866, 0xCA0F, 0x40CA, { 0x89, 0x97, 0xEF, 0xA6, 0x18, 0xB5, 0x0F, 0x99 } };
static const CLSID c_clsidKeyboard =
    { 0x4CE576FA, 0x83DC, 0x4F88, { 0x95, 0x1C, 0x9D, 0x07, 0x82, 0xB4, 0xE3, 0x76 } };
static const IID c_iidKeyboard =
    { 0x37C994E7, 0x432B, 0x4834, { 0xA2, 0xF7, 0xDC, 0xE1, 0xF1, 0x3B, 0x83, 0x4B } };
static const CLSID c_clsidPane =
    { 0xD5120AA3, 0x46BA, 0x44C5, { 0x82, 0x2D, 0xCA, 0x80, 0x92, 0xC1, 0xFC, 0x72 } };
static const IID c_iidPane =
    { 0x5752238B, 0x24F0, 0x495A, { 0x82, 0xF1, 0x2F, 0xD5, 0x93, 0x05, 0x67, 0x96 } };

/* A function is called by its place, as none of the headers has all three. */
enum { PANELS_ONKEY = 4, KEYBOARD_TOGGLE = 3, PANE_LOCATION = 6 };

typedef struct COMOBJECT {
    void **ppfn;
} COMOBJECT;

typedef HRESULT (WINAPI *PFNONKEY)(void *pThis, int nPanel);
typedef HRESULT (WINAPI *PFNTOGGLE)(void *pThis, HWND hwnd);
typedef HRESULT (WINAPI *PFNLOCATION)(void *pThis, RECT *prc);
typedef HRESULT (WINAPI *PFNISENABLED)(void *pThis, BYTE *pfEnabled);

static LONG s_fBusy;                /* one is on its way */

/* ---- The host's shell ---- */

static BOOL PressForPanel(int nPanel)
{
    IServiceProvider *psp = NULL;
    COMOBJECT *pPanels = NULL;
    BOOL fDone = FALSE;

    if (FAILED(CoCreateInstance(&c_clsidShell, NULL, CLSCTX_LOCAL_SERVER, &c_iidServiceProvider, (void **)&psp)))
        return FALSE;

    if (SUCCEEDED(psp->lpVtbl->QueryService(psp, &c_iidPanels, &c_iidPanels, (void **)&pPanels)) && pPanels != NULL)
    {
        fDone = SUCCEEDED(((PFNONKEY)pPanels->ppfn[PANELS_ONKEY])(pPanels, nPanel));
        ((IUnknown *)pPanels)->lpVtbl->Release((IUnknown *)pPanels);
    }

    psp->lpVtbl->Release(psp);
    return fDone;
}

static BOOL IsInputHostUp(void)
{
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe;
    DWORD idMine, idTheirs;
    BOOL fFound = FALSE;
    BOOL fMore;

    if (hSnapshot == INVALID_HANDLE_VALUE)
        return FALSE;

    pe.dwSize = sizeof(pe);
    for (fMore = Process32FirstW(hSnapshot, &pe); fMore && !fFound; fMore = Process32NextW(hSnapshot, &pe))
    {
        fFound = lstrcmpiW(pe.szExeFile, c_szInputHost) == 0 &&
            ProcessIdToSessionId(GetCurrentProcessId(), &idMine) &&
            ProcessIdToSessionId(pe.th32ProcessID, &idTheirs) && idMine == idTheirs;
    }

    CloseHandle(hSnapshot);
    return fFound;
}

/* The program with the panels comes some seconds after the host, and until then a press is lost. */
static BOOL OpenPanel(int nPanel, HWND hwndFront)
{
    BOOL fWasUp = IsInputHostUp();
    UINT cWaited;

    if (!PressForPanel(nPanel))
        return FALSE;
    if (fWasUp)
        return TRUE;

    for (cWaited = 0; !IsInputHostUp(); cWaited += POLL_MS)
    {
        if (cWaited >= INPUT_MS)
            return FALSE;
        Sleep(POLL_MS);
    }
    Sleep(SETTLE_MS);

    /* The user has gone elsewhere, and would get it there. */
    return GetForegroundWindow() != hwndFront || PressForPanel(nPanel);
}

/* ---- The touch keyboard ---- */

BOOL InputPanel_IsKeyboardUp(void)
{
    COMOBJECT *pPane = NULL;
    RECT rc;
    BOOL fUp = FALSE;

    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
        return FALSE;

    if (SUCCEEDED(CoCreateInstance(&c_clsidPane, NULL, CLSCTX_INPROC_SERVER, &c_iidPane, (void **)&pPane)))
    {
        SetRectEmpty(&rc);
        fUp = SUCCEEDED(((PFNLOCATION)pPane->ppfn[PANE_LOCATION])(pPane, &rc)) && !IsRectEmpty(&rc);
        ((IUnknown *)pPane)->lpVtbl->Release((IUnknown *)pPane);
    }

    CoUninitialize();
    return fUp;
}

/* It is not on the path. A 32-bit program is told of another folder first. */
static BOOL StartKeyboard(void)
{
    static const WCHAR *const c_apszFolders[] = {
        L"%CommonProgramW6432%\\microsoft shared\\ink\\TabTip.exe",
        L"%CommonProgramFiles%\\microsoft shared\\ink\\TabTip.exe",
    };
    WCHAR szProgram[MAX_PATH];
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_apszFolders); i++)
    {
        SHELLEXECUTEINFOW sei;

        if (ExpandEnvironmentStringsW(c_apszFolders[i], szProgram, ARRAYSIZE(szProgram)) == 0 ||
            GetFileAttributesW(szProgram) == INVALID_FILE_ATTRIBUTES)
            continue;

        ZeroMemory(&sei, sizeof(sei));
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
        sei.lpFile = szProgram;
        sei.nShow = SW_SHOWNORMAL;
        return ShellExecuteExW(&sei);
    }

    return FALSE;
}

static BOOL ToggleKeyboard(void)
{
    COMOBJECT *pKeyboard = NULL;
    BOOL fDone;
    UINT cWaited;

    /* When it is started it opens by itself. */
    if (FindWindowW(L"IPTip_Main_Window", NULL) == NULL)
    {
        if (!StartKeyboard())
            return FALSE;
        for (cWaited = 0; cWaited < KEYBOARD_MS; cWaited += POLL_MS)
        {
            if (InputPanel_IsKeyboardUp())
                return TRUE;
            Sleep(POLL_MS);
        }
    }

    if (FAILED(CoCreateInstance(&c_clsidKeyboard, NULL, CLSCTX_INPROC_HANDLER | CLSCTX_LOCAL_SERVER, &c_iidKeyboard,
        (void **)&pKeyboard)))
        return FALSE;
    fDone = SUCCEEDED(((PFNTOGGLE)pKeyboard->ppfn[KEYBOARD_TOGGLE])(pKeyboard, GetDesktopWindow()));
    ((IUnknown *)pKeyboard)->lpVtbl->Release((IUnknown *)pKeyboard);
    return fDone;
}

BOOL InputPanel_HasTouch(void)
{
    return GetSystemMetrics(SM_MAXIMUMTOUCHES) > 0;
}

/* ---- On a thread of its own ---- */

static DWORD WINAPI PanelThread(void *pv)
{
    int nPanel = (int)(INT_PTR)pv;
    HWND hwndFront = GetForegroundWindow();
    BOOL fDone = FALSE;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    if (AppHost_Hold())
        fDone = nPanel == INPUTPANEL_KEYBOARD ? ToggleKeyboard() : OpenPanel(nPanel, hwndFront);
    AppHost_LetGo(KEEP_MS);

    if (!fDone && nPanel == INPUTPANEL_KEYBOARD)
        fDone = g_sysint.StartCommand(L"osk.exe");
    if (!fDone)
        PostMessageW(g_hwndFrame, WM_PANELFAILED, (WPARAM)nPanel, 0);

    CoUninitialize();
    InterlockedExchange(&s_fBusy, FALSE);
    return 0;
}

static UINT GetName(int nPanel)
{
    return nPanel == INPUTPANEL_EMOJI ? IDS_PANEL_EMOJI :
        nPanel == INPUTPANEL_CLIPBOARD ? IDS_PANEL_CLIPBOARD : IDS_STATUS_TOUCH;
}

void InputPanel_Open(int nPanel)
{
    HANDLE hThread;

    if (!AppHost_IsThere())
    {
        if (nPanel == INPUTPANEL_KEYBOARD)
            g_sysint.StartCommand(L"osk.exe");
        return;
    }

    /* The key pressed again while it is on its way. */
    if (InterlockedExchange(&s_fBusy, TRUE))
        return;

    /* Some seconds without a word would sound like a dead key. */
    if (AppHost_GetState() != APPHOST_UP)
        VolumeBox_ShowWords(Str_Load(GetName(nPanel)), Str_Load(IDS_ONEMOMENT));

    AllowSetForegroundWindow(ASFW_ANY);
    hThread = CreateThread(NULL, 0, PanelThread, (void *)(INT_PTR)nPanel, 0, NULL);
    if (hThread != NULL)
        CloseHandle(hThread);
    else
        InterlockedExchange(&s_fBusy, FALSE);
}

/* ---- The keys ---- */

int InputPanel_GetClipboard(void)
{
    static const GUID c_iidClipboard2 =
        { 0xD2AC1B6A, 0xD29F, 0x554B, { 0xB3, 0x03, 0xF0, 0x45, 0x23, 0x45, 0xFE, 0x02 } };
    enum { CLIPBOARD_ISHISTORYENABLED = 10 };
    COMOBJECT *pClipboard;
    BYTE fEnabled = FALSE;
    HRESULT hr = E_FAIL;

    if (!WinRT_Begin(WINRT_ONETHREAD))
        return CLIPBOARD_KEPT;

    pClipboard = WinRT_GetFactory(L"Windows.ApplicationModel.DataTransfer.Clipboard", &c_iidClipboard2);
    if (pClipboard != NULL)
        hr = ((PFNISENABLED)pClipboard->ppfn[CLIPBOARD_ISHISTORYENABLED])(pClipboard, &fEnabled);
    WinRT_Release(pClipboard);
    WinRT_End();

    if (hr == HRESULT_FROM_WIN32(ERROR_SERVICE_DOES_NOT_EXIST) || hr == HRESULT_FROM_WIN32(ERROR_SERVICE_DISABLED))
        return CLIPBOARD_NOSERVICE;
    return SUCCEEDED(hr) && !fEnabled ? CLIPBOARD_OFF : CLIPBOARD_KEPT;
}

void InputPanel_OnKey(int nPanel)
{
    int nClipboard = nPanel == INPUTPANEL_CLIPBOARD ? g_sysint.GetClipboard() : CLIPBOARD_KEPT;

    /* Nothing at all would open then. */
    if (nClipboard == CLIPBOARD_NOSERVICE)
    {
        Msg_Show(NULL, IDS_CLIPBOARD_NOSERVICE, NULL, NULL, MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
        return;
    }
    if (nClipboard == CLIPBOARD_OFF)
    {
        if (Msg_Show(NULL, IDS_CLIPBOARD_OFF, NULL, NULL, MB_OKCANCEL | MB_ICONINFORMATION | MB_SETFOREGROUND) == IDOK)
            AppWatch_Open(L"ms-settings:clipboard");
        return;
    }

    g_sysint.OpenInputPanel(nPanel);
}

void InputPanel_OnFailed(int nPanel)
{
    Msg_Show(NULL, IDS_PANEL_FAILED, Str_Load(GetName(nPanel)), NULL, MB_OK | MB_ICONEXCLAMATION | MB_SETFOREGROUND);
}
