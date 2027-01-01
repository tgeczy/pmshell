/*
 * UTIL.H
 *   Small helpers: memory, strings, paths, windows and message boxes.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Memory from the process heap. New memory is always zeroed. */
void  *Mem_Alloc(SIZE_T cb);
void  *Mem_Realloc(void *pv, SIZE_T cb);
void   Mem_Free(void *pv);

/*
 * Copies or appends a string into a buffer of cchDest characters. The
 * result is cut short if it does not fit, and always ends in a zero.
 */
void   Str_Copy(WCHAR *pszDest, UINT cchDest, const WCHAR *pszSrc);
void   Str_Cat(WCHAR *pszDest, UINT cchDest, const WCHAR *pszSrc);

/* A heap copy of a string; free it with Mem_Free. */
WCHAR *Str_Dup(const WCHAR *psz);

/* A string resource. The text stays valid for the next few calls. */
const WCHAR *Str_Load(UINT ids);

/* The name for a menu or a button, with & before the first chKey in it; in another language it may not be there. */
void Str_Underline(WCHAR *pszOut, UINT cchOut, const WCHAR *pszName, WCHAR chKey);

/* pszDir + '\' + pszName. Either part may be empty. FALSE if it did not fit and is cut short. */
/* "%SystemRoot%" and the like. FALSE, and nothing in pszOut, if it does not fit. */
BOOL   Path_Expand(const WCHAR *psz, WCHAR *pszOut, UINT cchOut);

BOOL   Path_Join(WCHAR *pszOut, UINT cchOut, const WCHAR *pszDir, const WCHAR *pszName);

/* TRUE if the name can be a file or folder name. Trims it in place. */
BOOL   Path_IsValidName(WCHAR *pszName);

/*
 * Splits a command line into the program, which is copied out without
 * its quotes, and the arguments, which are returned. A line that names
 * an existing file as it stands is all program, even with spaces and no
 * quotes around it.
 */
const WCHAR *Path_SplitCommand(const WCHAR *pszCommand, WCHAR *pszProgram, UINT cchProgram);

/* The file name of the program a window belongs to, without its folder; "" if it is gone. */
void   Window_GetProgram(HWND hwnd, WCHAR *pszOut, UINT cchOut);

/* Programs with fewer rights than this one may send it WM_COPYDATA as well. */
void   Window_LetEveryoneIn(HWND hwnd);

/*
 * A message box with the program's title. The string resource may hold
 * one or two %s; pszArg1 and pszArg2 fill them.
 */
int    Msg_Show(HWND hwndOwner, UINT idsText, const WCHAR *pszArg1, const WCHAR *pszArg2, UINT uFlags);
int    Msg_ShowThree(HWND hwndOwner, UINT idsText, const WCHAR *pszArg1, const WCHAR *pszArg2, const WCHAR *pszArg3,
    UINT uFlags);

/* "&3 Games" for a menu: nDigit is what to press for it, or 0. An & in the name is not a letter to press. */
void Menu_FormatEntry(UINT nDigit, const WCHAR *pszName, WCHAR *pszOut, UINT cchOut);

/* A library from the folder of Windows, and from nowhere else: PMShell may be running as administrator. */
HMODULE Library_LoadSystem(const WCHAR *pszName);

/* As Windows tells it to a program without a manifest for it: never more than 6.2. */
BOOL Windows_IsAtLeast(DWORD dwMajor, DWORD dwMinor);
