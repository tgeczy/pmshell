/*
 * INPUTPANEL.H
 *   Microsoft's panels to put text in with: the emoji, the last things
 *   copied, and the touch keyboard. They come from the program that runs
 *   apps, see apphost.h; Explorer only has the keys for them.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The first ones have the numbers Windows knows them by. */
enum { INPUTPANEL_EMOJI = 1, INPUTPANEL_CLIPBOARD = 3, INPUTPANEL_KEYBOARD = 100 };

/*
 * Opens one for the program in front, or closes it. The first time takes
 * some seconds, so this does not wait. Without the host the touch keyboard
 * is Windows' On-Screen Keyboard, and the others do nothing.
 */
void InputPanel_Open(int nPanel);

/* What the key of one does: the above, or why it cannot. */
void InputPanel_OnKey(int nPanel);

/* Sent to the frame when one did not open; wParam is which. */
#define WM_PANELFAILED  (WM_APP + 10)

void InputPanel_OnFailed(int nPanel);

/* Whether Windows keeps more than the last thing copied. */
enum {
    CLIPBOARD_OFF,          /* the user can turn it on in Settings */
    CLIPBOARD_NOSERVICE,    /* what does it is turned off on this computer, and Settings cannot help */
    CLIPBOARD_KEPT          /* also if Windows does not say */
};

int InputPanel_GetClipboard(void);

/* TRUE while the touch keyboard is on the screen. For a thread of its own. */
BOOL InputPanel_IsKeyboardUp(void);

/* TRUE if the screen can be touched. */
BOOL InputPanel_HasTouch(void);
