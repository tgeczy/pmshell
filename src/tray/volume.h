/*
 * VOLUME.H
 *   How loud the computer is: the sound device in use, as a whole.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

typedef struct VOLUME {
    UINT uPercent;
    BOOL fMuted;
} VOLUME;

/* What the volume keys of Windows do; VOLUME_ASK is no key and changes nothing. */
enum { VOLUME_UP, VOLUME_DOWN, VOLUME_MUTE, VOLUME_ASK };

/* Does it. *pv is the volume after that; FALSE if there is no sound device, or it has no volume. */
BOOL Volume_Press(int nKey, VOLUME *pv);

/* The steps of Windows XP, which leaves them to the shell. Later versions have steps of their own. */
void Volume_StepOld(VOLUME *pv, int nKey);
