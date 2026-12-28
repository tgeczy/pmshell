/*
 * STARTSOUND.C
 *   The sound of Windows starting, from Windows Vista on.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include <mmsystem.h>
#include "startsound.h"
#include "util.h"

/* Who asks: the sign-in screen is 0. */
#define ASKED_BY_SHELL  1

typedef BOOL (WINAPI *PLAYSOUNDPROC)(LPCWSTR pszSound, HMODULE hmod, DWORD fdwSound);
typedef BOOL (WINAPI *ISWOW64PROCESSPROC)(HANDLE hProcess, BOOL *pfWow64);

typedef struct LOGONSOUND LOGONSOUND;

typedef struct LOGONSOUNDVTBL {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(LOGONSOUND *pThis, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(LOGONSOUND *pThis);
    ULONG   (STDMETHODCALLTYPE *Release)(LOGONSOUND *pThis);
    HRESULT (STDMETHODCALLTYPE *PlayIfNecessary)(LOGONSOUND *pThis, int nAskedBy);
} LOGONSOUNDVTBL;

struct LOGONSOUND { const LOGONSOUNDVTBL *lpVtbl; };

static const CLSID c_clsidLogonSound =
    { 0xA0D018EE, 0x1100, 0x4389, { 0xAB, 0x44, 0x46, 0x4F, 0xAF, 0x00, 0x12, 0x88 } };

/* Windows 10 and 11, then Windows 7: the same function under two names. */
static const IID c_aiidLogonSound[] = {
    { 0xC35243EA, 0x4CFC, 0x435A, { 0x91, 0xC2, 0x9D, 0xBD, 0xEC, 0xBF, 0xFC, 0x95 } },
    { 0x9E1AA054, 0x1F71, 0x4C1E, { 0xAC, 0xCC, 0x49, 0x4C, 0x05, 0x1F, 0xB3, 0x39 } }
};

/* A 32-bit program in a 64-bit Windows does not see that the sound was played, and it would come twice. */
static BOOL IsHalfBlind(void)
{
#ifdef _WIN64
    return FALSE;
#else
    ISWOW64PROCESSPROC pfn = (ISWOW64PROCESSPROC)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process");
    BOOL fWow64 = FALSE;

    return pfn != NULL && pfn(GetCurrentProcess(), &fWow64) && fWow64;
#endif
}

static HMODULE LoadSystem(const WCHAR *pszName)
{
    WCHAR szFolder[MAX_PATH];
    WCHAR szPath[MAX_PATH];

    if (GetSystemDirectoryW(szFolder, ARRAYSIZE(szFolder)) == 0 ||
        !Path_Join(szPath, ARRAYSIZE(szPath), szFolder, pszName))
        return NULL;
    return LoadLibraryW(szPath);
}

/* TRUE if Windows plays the sound now. */
static BOOL AskWindows(void)
{
    LOGONSOUND *pSound = NULL;
    HRESULT hr = E_FAIL;
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aiidLogonSound) && pSound == NULL; i++)
    {
        if (FAILED(CoCreateInstance(&c_clsidLogonSound, NULL, CLSCTX_INPROC_SERVER, &c_aiidLogonSound[i], (void **)&pSound)))
            pSound = NULL;
    }
    if (pSound == NULL)
        return FALSE;

    /* It plays on after the call has returned, so its code has to stay. */
    LoadSystem(L"authui.dll");
    hr = pSound->lpVtbl->PlayIfNecessary(pSound, ASKED_BY_SHELL);
    pSound->lpVtbl->Release(pSound);
    return hr == S_OK;
}

static void PlaySignInSound(void)
{
    HMODULE hWinmm = LoadSystem(L"winmm.dll");
    PLAYSOUNDPROC pfn = hWinmm ? (PLAYSOUNDPROC)(void *)GetProcAddress(hWinmm, "PlaySoundW") : NULL;

    if (pfn != NULL)
        pfn(L"WindowsLogon", NULL, SND_ALIAS | SND_ASYNC | SND_NODEFAULT);
}

void StartSound_PlayIfNecessary(void)
{
    if (!Windows_IsAtLeast(6, 0) || IsHalfBlind())
        return;

    if (!AskWindows() && !Windows_IsAtLeast(6, 2))
        PlaySignInSound();
}
