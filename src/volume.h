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

/* FALSE if there is no sound device, or it has no volume. */
BOOL Volume_Get(VOLUME *pv);
BOOL Volume_Set(const VOLUME *pv);

/* What the volume keys of Windows do. */
enum { VOLUME_UP, VOLUME_DOWN, VOLUME_MUTE };

/*
 * The volume after one of these keys. fOld is for Windows XP, whose steps
 * are wider, and where up and down leave the sound off if it is.
 */
void Volume_Step(VOLUME *pv, int nKey, BOOL fOld);
