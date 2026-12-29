/*
 * ALIASSOUND.H
 *   Sounds that belong to an event of Windows, such as a notification.
 *   Which file that is, or none, is chosen in Windows, under Sound in
 *   Control Panel.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Windows' name for the sound of a notification: the balloons of Windows 7 and older, the toasts of the newer ones. */
#define SOUND_BALLOON   L"SystemNotification"
#define SOUND_TOAST     L"Notification.Default"

/* Plays the sound of the event and does not wait for its end. Silent if there is none. */
void AliasSound_Play(const WCHAR *pszEvent);
