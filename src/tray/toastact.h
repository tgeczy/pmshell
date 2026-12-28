/*
 * TOASTACT.H
 *   Tells a program that its toast, or a button on it, was clicked.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "toastxml.h"

/* Sent to the frame if the program could not be told; lParam is its name, for Mem_Free. It is only opened then. */
#define WM_TOASTFAILED  (WM_APP + 11)

/*
 * What is in a toast of pszApp, see toastdb.h, with only the buttons that
 * can be pressed from here. An app that Windows alone can tell of a click
 * is opened by one, and a reply typed for it would be lost.
 */
BOOL ToastAct_Get(const WCHAR *pszApp, UINT uId, TOAST *pt);

/*
 * pszApp: the program, by Windows' name for it. With the action goes what
 * is typed and chosen in the toast. FALSE if the program cannot be told of
 * such a thing; else that is done on a thread of its own, as it may have
 * to start first.
 */
BOOL ToastAct_Tell(const WCHAR *pszApp, const TOASTACTION *pa, const TOAST *pt);
