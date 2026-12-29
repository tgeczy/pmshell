/*
 * NOTEBOX.H
 *   In the list of notifications: what the chosen one asks for. Its
 *   buttons, such as Reply, a box to type in, and one to choose from.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* When the dialog opens. */
void NoteBox_Begin(HWND hwndDlg);

/* While none of the notifications has buttons, the list has their place. Again when one has come. */
void NoteBox_Place(HWND hwndDlg);
void NoteBox_End(void);

/* Another notification was chosen in the list. */
void NoteBox_Choose(HWND hwndDlg, DWORD idNote);

/*
 * nControl: what was pressed; IDOK, the Enter key, counts in the box to type in.
 * NOTEBOX_NOT if it is none of these buttons.
 */
enum { NOTEBOX_NOT, NOTEBOX_CLOSE, NOTEBOX_STAY };
int NoteBox_Press(HWND hwndDlg, int nControl);
