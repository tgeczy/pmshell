/********************************************************************

   wfxp.c

   Lets File Manager start on Windows XP when it is built with GCC.

   GCC links to the C runtime that is part of Windows, msvcrt.dll, and
   the one in Windows XP has none of the "_s" functions that File
   Manager uses: Windows would not start the program at all. They are
   here instead. Most are called through a pointer with the name of the
   function and "__imp_" before it, so those pointers are what this file
   has to have.

   With Microsoft's compiler the runtime is inside the program, and this
   file is empty.

   Unlike the real ones these do not end the program when a text does
   not fit: the target is emptied and an error is given back.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#ifdef __MINGW32__

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <wchar.h>

#ifdef _WIN64
#define IMPORTED(name)  __imp_##name
#else
#define IMPORTED(name)  _imp__##name        /* the compiler adds one more "_" */
#endif

#define WHAT_FITS   ((size_t)-1)            /* _TRUNCATE */

/* Adds up to cchMost characters of pszSource at iAt of a text of cchTarget. */
static errno_t PutAt(wchar_t *pszTarget, size_t cchTarget, size_t iAt, const wchar_t *pszSource, size_t cchMost)
{
    size_t i;

    if (pszTarget == NULL || cchTarget == 0)
        return EINVAL;

    for (i = 0; pszSource != NULL && i < cchMost && pszSource[i] != L'\0'; i++)
    {
        if (iAt + i + 1 >= cchTarget)
        {
            if (cchMost == WHAT_FITS)
                break;
            pszTarget[0] = L'\0';
            return ERANGE;
        }
        pszTarget[iAt + i] = pszSource[i];
    }

    pszTarget[iAt + i] = L'\0';
    return pszSource != NULL ? 0 : EINVAL;
}

static errno_t __cdecl CopyMost(wchar_t *pszTarget, size_t cchTarget, const wchar_t *pszSource, size_t cchMost)
{
    return PutAt(pszTarget, cchTarget, 0, pszSource, cchMost);
}

/* All of it or nothing: cchTarget characters never fit, for the end takes one. */
static errno_t __cdecl Copy(wchar_t *pszTarget, size_t cchTarget, const wchar_t *pszSource)
{
    return PutAt(pszTarget, cchTarget, 0, pszSource, cchTarget);
}

static errno_t __cdecl AppendMost(wchar_t *pszTarget, size_t cchTarget, const wchar_t *pszSource, size_t cchMost)
{
    size_t cch = 0;

    while (pszTarget != NULL && cch < cchTarget && pszTarget[cch] != L'\0')
        cch++;
    return cch < cchTarget ? PutAt(pszTarget, cchTarget, cch, pszSource, cchMost) : EINVAL;
}

static errno_t __cdecl Lower(wchar_t *psz, size_t cch)
{
    if (psz == NULL || wcsnlen(psz, cch) == cch)
        return EINVAL;

    _wcslwr(psz);
    return 0;
}

/* The one that is called by its own name, and not through a pointer. */
int __cdecl swprintf_s(wchar_t *pszTarget, size_t cchTarget, const wchar_t *pszFormat, ...)
{
    va_list args;
    int cch;

    if (pszTarget == NULL || cchTarget == 0)
        return -1;

    va_start(args, pszFormat);
    cch = _vsnwprintf(pszTarget, cchTarget, pszFormat, args);
    va_end(args);

    if (cch < 0 || (size_t)cch >= cchTarget)
    {
        pszTarget[0] = L'\0';
        return -1;
    }
    return cch;
}

errno_t (__cdecl *IMPORTED(wcscpy_s))(wchar_t *, size_t, const wchar_t *) = Copy;
errno_t (__cdecl *IMPORTED(wcsncpy_s))(wchar_t *, size_t, const wchar_t *, size_t) = CopyMost;
errno_t (__cdecl *IMPORTED(wcsncat_s))(wchar_t *, size_t, const wchar_t *, size_t) = AppendMost;
errno_t (__cdecl *IMPORTED(_wcslwr_s))(wchar_t *, size_t) = Lower;

#endif
