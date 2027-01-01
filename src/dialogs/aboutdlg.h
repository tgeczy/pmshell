/*
 * ABOUTDLG.H
 *   About PMShell: its picture, and in a field to read and copy from, the
 *   version, which Windows this is, the memory in use, the licence and the
 *   address on the web. That is also what somebody is asked who tells us
 *   of a fault.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

void AboutDlg_Show(HWND hwndOwner);

/* What is in the field. The lines end with "\n". */
void AboutDlg_GetText(WCHAR *pszOut, UINT cchOut);
