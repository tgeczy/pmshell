/*
 * WINRT.H
 *   Calling the Windows Runtime of Windows 8 and later from plain C.
 *
 *   Not every compiler has its interfaces in the headers, so a function is
 *   called by its place in the interface, as Microsoft's SDK lists them.
 *   Each of these returns NULL or 0 if there is no such thing, and takes
 *   NULL for an answer to that, so that calls can follow each other and
 *   only the last answer has to be looked at.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The same in every interface that has them. */
enum {
    VECTOR_GETAT                = 6,
    VECTOR_SIZE                 = 7
};

/* What the thread is: one with windows and a queue of its own, or one that anybody may call. */
enum { WINRT_ONETHREAD = 0, WINRT_ANYTHREAD = 1 };

/* For the thread that calls it. FALSE before Windows 8; then there is nothing to end. */
BOOL WinRT_Begin(int nType);
void WinRT_End(void);

/* What makes the objects of a class, or tells of them. */
void *WinRT_GetFactory(const WCHAR *pszClass, const GUID *piid);

void WinRT_Release(void *pv);

/* The object by another of its interfaces; NULL if it does not have that one. */
void *WinRT_Query(void *pv, const GUID *piid);

/* A function that takes and gives nothing. */
BOOL WinRT_Call(void *pv, int iFunction);

/* What a function gives: another object. */
void *WinRT_Get(void *pv, int iFunction);
void *WinRT_GetByNumber(void *pv, int iFunction, UINT u);
void *WinRT_GetByName(void *pv, int iFunction, const WCHAR *pszName);
UINT  WinRT_GetNumber(void *pv, int iFunction);

/* Adds a text to what is in pszOut; FALSE if there was nothing to add. */
BOOL WinRT_AddString(void *pv, int iFunction, WCHAR *pszOut, UINT cchOut);

/*
 * Waits for what an operation was asked for: dwMost milliseconds, and not
 * after hStop is set, which may be NULL. FALSE if it did not come.
 */
BOOL WinRT_Wait(void *pvOperation, DWORD dwMost, HANDLE hStop);

/* The same, and returns the object that came. */
void *WinRT_GetAnswer(void *pvOperation, DWORD dwMost, HANDLE hStop);
