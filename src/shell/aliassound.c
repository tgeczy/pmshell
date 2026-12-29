/*
 * ALIASSOUND.C
 *   Sounds that belong to an event of Windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include <mmsystem.h>
#include "aliassound.h"
#include "util.h"

/* Windows Vista and later: it goes with the volume of the system's sounds, not with that of PMShell. */
#ifndef SND_SYSTEM
#define SND_SYSTEM      0x00200000
#endif

typedef BOOL (WINAPI *PLAYSOUNDPROC)(LPCWSTR pszSound, HMODULE hmod, DWORD fdwSound);

void AliasSound_Play(const WCHAR *pszEvent)
{
    /* Loaded with the first sound, and kept: it plays on after the call has returned. */
    static PLAYSOUNDPROC s_pfn;
    static BOOL s_fLooked;

    if (!s_fLooked)
    {
        WCHAR szFolder[MAX_PATH];
        WCHAR szPath[MAX_PATH];
        HMODULE hWinmm = NULL;

        s_fLooked = TRUE;
        if (GetSystemDirectoryW(szFolder, ARRAYSIZE(szFolder)) != 0 &&
            Path_Join(szPath, ARRAYSIZE(szPath), szFolder, L"winmm.dll"))
            hWinmm = LoadLibraryW(szPath);
        if (hWinmm != NULL)
            s_pfn = (PLAYSOUNDPROC)(void *)GetProcAddress(hWinmm, "PlaySoundW");
    }

    if (s_pfn != NULL)
        s_pfn(pszEvent, NULL, SND_ALIAS | SND_ASYNC | SND_NODEFAULT | (Windows_IsAtLeast(6, 0) ? SND_SYSTEM : 0));
}
