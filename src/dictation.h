/*
 * DICTATION.H
 *   Windows+H: the user speaks, and Windows writes it in the program that
 *   is in front.
 *
 *   The class that does it is part of Windows 11 and answers any program,
 *   but Microsoft has not written it down. Where it is missing, Windows'
 *   older Speech Recognition or Voice Access is started in its place.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Sent to the frame when there is something to tell; wParam is a DICTATION_*. */
#define WM_DICTATION    (WM_APP + 9)

enum {
    DICTATION_LISTENING,
    DICTATION_STOPPED,
    DICTATION_FAILED,
    DICTATION_NOCONNECTION,
    DICTATION_NOMICROPHONE,
    DICTATION_NOTEXTFIELD,
    DICTATION_NOTALLOWED,       /* the user has to turn it on in Settings first */
    DICTATION_NOLANGUAGE,
    DICTATION_MICROPHONEOFF     /* Settings keeps it from programs */
};

/* Begins to listen, or stops. FALSE if this Windows does not have it. */
BOOL Dictation_Toggle(void);

/* What Windows+H does: the above, or what this Windows has in its place. */
void Dictation_OnKey(void);

/* Shows what WM_DICTATION tells. */
void Dictation_On(int nWhat);
