/*
 * TEST_MEDIAKEYS.C
 *   The keys for volume, play and skip. They are told to the frame the way
 *   Windows does it; the sound of this computer is never touched.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "media.h"
#include "resource.h"
#include "volume.h"
#include "volumebox.h"

#define SHELL_APPCOMMAND    12
#define KEY_MUTE            8
#define KEY_DOWN            9
#define KEY_UP              10

static void Press(UINT uCommand)
{
    SendMessageW(g_hwndFrame, RegisterWindowMessageW(L"SHELLHOOK"), SHELL_APPCOMMAND, MAKELPARAM(0, uCommand));
}

static HWND Box(void)
{
    HWND hwnd = NULL;
    DWORD idProcess;

    while ((hwnd = FindWindowExW(NULL, hwnd, VOLUMEBOX_CLASS, NULL)) != NULL)
    {
        GetWindowThreadProcessId(hwnd, &idProcess);
        if (idProcess == GetCurrentProcessId())
            break;
    }
    return hwnd;
}

/* What the box says beside the word "Volume". */
static const WCHAR *Shown(void)
{
    static WCHAR s_szText[64];
    HWND hwndBox = Box();

    s_szText[0] = L'\0';
    if (hwndBox != NULL)
        GetWindowTextW(GetWindow(GetWindow(hwndBox, GW_CHILD), GW_HWNDLAST), s_szText, ARRAYSIZE(s_szText));
    return s_szText;
}

static void LetItGo(void)
{
    HWND hwndBox = Box();

    if (hwndBox != NULL)
        SendMessageW(hwndBox, WM_TIMER, 1, 0);
}

static UINT After(UINT uPercent, int nKey)
{
    VOLUME volume;

    volume.uPercent = uPercent;
    volume.fMuted = TRUE;
    Volume_StepOld(&volume, nKey);

    /* Up and down leave the sound off if it is. */
    CHECK(volume.fMuted);
    return volume.uPercent;
}

/* As measured with Explorer on Windows XP. */
static void windows_xp_has_its_own_steps(void)
{
    CHECK_INT(After(50, VOLUME_UP), 52);
    CHECK_INT(After(52, VOLUME_UP), 56);
    CHECK_INT(After(50, VOLUME_DOWN), 48);
    CHECK_INT(After(47, VOLUME_UP), 48);
    CHECK_INT(After(97, VOLUME_UP), 100);
    CHECK_INT(After(100, VOLUME_UP), 100);
    CHECK_INT(After(3, VOLUME_DOWN), 0);
    CHECK_INT(After(0, VOLUME_DOWN), 0);
}

static void the_volume_changes_and_is_shown(void)
{
    HWND hwndBox;

    Fixture_Reset();
    g_outside.uVolume = 48;
    Press(KEY_UP);
    CHECK_INT(g_outside.uVolume, 50);
    CHECK_INT(g_outside.cVolumeKeys, 1);
    CHECK_STR(Shown(), L"50%");
    hwndBox = Box();
    CHECK(hwndBox != NULL);
    CHECK(IsWindowVisible(hwndBox));

    /* A screen reader listens to a program behind the others only from a window that stays on top. */
    CHECK((GetWindowLongPtrW(hwndBox, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);

    g_outside.uVolume = 98;
    Press(KEY_UP);
    CHECK_STR(Shown(), L"100%");
    CHECK(Box() == hwndBox);

    LetItGo();
    CHECK(Box() == NULL);
}

static void the_keyboard_stays_where_it_is(void)
{
    HWND hwndFocus, hwndActive;

    Fixture_Reset();
    g_outside.uVolume = 50;
    hwndFocus = GetFocus();
    hwndActive = GetActiveWindow();
    Press(KEY_DOWN);
    CHECK(Box() != NULL);
    CHECK(GetFocus() == hwndFocus);
    CHECK(GetActiveWindow() == hwndActive);
    LetItGo();
    CHECK(GetFocus() == hwndFocus);
}

static void mute_is_a_switch(void)
{
    Fixture_Reset();
    g_outside.uVolume = 48;
    Press(KEY_MUTE);
    CHECK(g_outside.fMuted);
    CHECK_INT(g_outside.uVolume, 48);
    CHECK_STR(Shown(), L"Muted");
    Press(KEY_MUTE);
    CHECK(!g_outside.fMuted);
    CHECK_STR(Shown(), L"48%");
    LetItGo();
}

static void without_a_sound_device_the_key_says_so(void)
{
    Fixture_Reset();
    g_outside.fNoSound = TRUE;
    Press(KEY_UP);
    CHECK_STR(Shown(), L"No sound device");
    CHECK_INT(g_outside.cVolumeKeys, 0);
    LetItGo();
}

static void play_and_skip_go_to_what_plays(void)
{
    static const struct { UINT uCommand; int nMedia; } c_aKeys[] = {
        { 11, MEDIA_NEXT }, { 12, MEDIA_PREVIOUS }, { 13, MEDIA_STOP }, { 14, MEDIA_PLAYPAUSE }, { 46, MEDIA_PLAY }, { 47, MEDIA_PAUSE }
    };
    UINT i;

    Fixture_Reset();
    for (i = 0; i < ARRAYSIZE(c_aKeys); i++)
    {
        Press(c_aKeys[i].uCommand);
        CHECK_INT(g_outside.cMediaTold, (int)i + 1);
        CHECK_INT(g_outside.nMediaTold, c_aKeys[i].nMedia);
    }
    CHECK_INT(g_outside.cVolumeKeys, 0);
    CHECK(Box() == NULL);
}

/* Windows also tells of windows that come and go. */
static void other_news_for_the_shell_is_no_key(void)
{
    Fixture_Reset();
    SendMessageW(g_hwndFrame, RegisterWindowMessageW(L"SHELLHOOK"), 1, MAKELPARAM(0, KEY_UP));
    Press(1);
    CHECK_INT(g_outside.cVolumeKeys, 0);
    CHECK_INT(g_outside.cMediaTold, 0);
    CHECK(Box() == NULL);
}

void Tests_MediaKeys(void)
{
    Test_Suite("The keys for volume and media");

    RUN(windows_xp_has_its_own_steps);
    RUN(the_volume_changes_and_is_shown);
    RUN(the_keyboard_stays_where_it_is);
    RUN(mute_is_a_switch);
    RUN(without_a_sound_device_the_key_says_so);
    RUN(play_and_skip_go_to_what_plays);
    RUN(other_news_for_the_shell_is_no_key);
}
