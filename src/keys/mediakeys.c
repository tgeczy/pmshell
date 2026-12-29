/*
 * MEDIAKEYS.C
 *   The volume keys and the keys for play, pause and skip. Those that
 *   start a program come the same way, and go to launchkeys.h.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "mediakeys.h"
#include "attention.h"
#include "launchkeys.h"
#include "desks.h"
#include "explorerwin.h"
#include "media.h"
#include "sysint.h"
#include "volume.h"
#include "volumebox.h"

/* Of winuser.h, where the headers are set to an older Windows. */
#ifndef HSHELL_APPCOMMAND
#define HSHELL_APPCOMMAND   12
#endif
#define WINDOW_ACTIVATEDFULL 0x8004     /* above it is one that fills the screen */
#define COMMAND_OF(lParam)  (HIWORD(lParam) & 0x0FFF)

static const struct {
    UINT uCommand;          /* APPCOMMAND_* */
    int  nVolume;           /* one of VOLUME_*, or -1 */
    int  nMedia;            /* one of MEDIA_* */
} c_aCommands[] = {
    { 8,  VOLUME_MUTE, 0 },
    { 9,  VOLUME_DOWN, 0 },
    { 10, VOLUME_UP,   0 },
    { 11, -1, MEDIA_NEXT },
    { 12, -1, MEDIA_PREVIOUS },
    { 13, -1, MEDIA_STOP },
    { 14, -1, MEDIA_PLAYPAUSE },
    { 46, -1, MEDIA_PLAY },
    { 47, -1, MEDIA_PAUSE },
};

typedef BOOL (WINAPI *SHELLHOOKPROC)(HWND hwnd);

BOOL MediaKeys_Hear(BOOL fHear)
{
    /* In every Windows from 2000 on, but not in every compiler's library. */
    SHELLHOOKPROC pfn = (SHELLHOOKPROC)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"),
        fHear ? "RegisterShellHookWindow" : "DeregisterShellHookWindow");

    return pfn != NULL && pfn(g_hwndFrame);
}

static void ChangeVolume(int nKey)
{
    VOLUME volume;

    VolumeBox_Show(g_sysint.PressVolumeKey(nKey, &volume) ? &volume : NULL);
}

BOOL MediaKeys_OnMessage(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    static UINT s_uShellHook;
    UINT i;

    if (s_uShellHook == 0)
        s_uShellHook = RegisterWindowMessageW(L"SHELLHOOK");
    if (uMsg != s_uShellHook || uMsg == 0)
        return FALSE;

    if (wParam == HSHELL_APPCOMMAND && LaunchKeys_On((UINT)COMMAND_OF(lParam)))
        return TRUE;

    if (wParam != HSHELL_APPCOMMAND)
        Attention_OnShellHook(wParam, (HWND)lParam);
    if (wParam == HSHELL_WINDOWACTIVATED || wParam == WINDOW_ACTIVATEDFULL)
        Desks_OnActivated((HWND)lParam);
    if (wParam == HSHELL_WINDOWCREATED)
        ExplorerWin_OnNewWindow((HWND)lParam);

    for (i = 0; wParam == HSHELL_APPCOMMAND && i < ARRAYSIZE(c_aCommands); i++)
    {
        if (c_aCommands[i].uCommand != (UINT)COMMAND_OF(lParam))
            continue;
        if (c_aCommands[i].nVolume >= 0)
            ChangeVolume(c_aCommands[i].nVolume);
        else
            g_sysint.TellMedia(c_aCommands[i].nMedia);
        break;
    }

    return TRUE;
}
