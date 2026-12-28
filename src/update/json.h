/*
 * JSON.H
 *   Reads what a web service answers, in JSON, without making a tree of
 *   it: a value is a piece of the text, and one asks it for what is in it.
 *   Text that is cut short or not JSON gives nothing, never a crash.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* A value: from its first character to the one after its last. */
typedef struct JSON {
    const char *pch;
    const char *pchEnd;
} JSON;

/* The whole text as one value. FALSE if it does not hold one to its end. */
BOOL Json_Open(const char *pch, DWORD cb, JSON *pjs);

/* What an object has under this name. */
BOOL Json_GetMember(const JSON *pjs, const char *pszName, JSON *pjsOut);

/* The elements of an array one after the other. Begin with ZeroMemory on *pjsElement. */
BOOL Json_NextElement(const JSON *pjs, JSON *pjsElement);

/* A string, FALSE if it is none or does not fit; a whole number that is not negative; and true. */
BOOL Json_GetString(const JSON *pjs, const char *pszName, WCHAR *pszOut, UINT cchOut);
BOOL Json_GetNumber(const JSON *pjs, const char *pszName, DWORD *pdwOut);
BOOL Json_IsTrue(const JSON *pjs, const char *pszName);
