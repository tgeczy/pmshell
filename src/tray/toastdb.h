/*
 * TOASTDB.H
 *   The database in which Windows 10 and 11 keep the toasts.
 *
 *   Asking Windows for them, see toast.c, takes a second or more, makes it
 *   write megabytes, and leaves out the buttons. Reading them here takes
 *   some milliseconds and writes nothing. The database is the user's own,
 *   and is opened only to be read. Microsoft does not describe it, so all
 *   of this may fail, and then the toasts are asked for as before.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "toastxml.h"

/* A toast in the database, by Windows' number for it. */
typedef struct TOASTROW {
    UINT  uId;
    WCHAR szApp[130];       /* the app, by Windows' name for it */
} TOASTROW;

/* All there are, for Mem_Free; NULL if they cannot be read. */
TOASTROW *ToastDb_List(UINT *pcRows);

/* What is in one. FALSE if it is not there any more. */
BOOL ToastDb_Get(UINT uId, TOAST *pt);
