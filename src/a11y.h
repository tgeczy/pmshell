/*
 * A11Y.H
 *   What a screen reader needs from a plain Win32 list: a name, and an
 *   item that is always selected, so that there is something to read.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * Gives a control a name of its own. A list view has no caption and its
 * window text is not read, so without this a screen reader says "list"
 * and no more.
 */
void A11y_SetName(HWND hwnd, const WCHAR *pszName);

/* What is read after the name when the keyboard comes to the control, but not again when only the name changes. */
void A11y_SetDescription(HWND hwnd, const WCHAR *pszText);

/*
 * Says that a control's name has changed. A screen reader reads the new
 * name out if the keyboard is on that control.
 */
void A11y_NameChanged(HWND hwnd);

/* Says that the keyboard is on this control, for when a screen reader has lost it. */
void A11y_TellFocus(HWND hwnd);

/*
 * Has a screen reader read out the text of a status control, without
 * moving the keyboard there. For news the user did not ask for but
 * needs: what a search has found so far, for example.
 */
void A11y_AnnounceStatus(HWND hwndStatus);

/*
 * The default action of each line of a list, such as a double tap on a
 * touch screen: Windows promises a double click there, and then refuses
 * it. The window the list is in gets uMsg, posted, with the line.
 */
void A11y_SetLineAction(HWND hwndList, UINT uMsg);

/* Takes the name back; call before the control is destroyed. */
void A11y_ClearName(HWND hwnd);

/*
 * Selects and focuses the first item if the list has items and none is
 * selected. A list that takes the focus with no item selected reads as
 * empty, and the first arrow key is lost on choosing an item.
 */
void A11y_EnsureListSelection(HWND hwndList);

/* Says once more that the user is on their item, so that it is read again. */
void A11y_TellListItem(HWND hwndList);

/* Selects one item, gives it the focus mark and scrolls it into view. */
void A11y_SelectListItem(HWND hwndList, int iItem);

/*
 * For a list shown as a grid of icons; call it on LVN_KEYDOWN. Up and
 * Down move by rows there, and where no item stands right above or
 * below they do nothing, which to a screen reader is a dead key. With
 * this the arrow steps to the neighbouring item instead, so that Down
 * falls silent only on the last item and Up only on the first.
 */
void A11y_StepWhereGridEnds(HWND hwndList, UINT vkKey);
