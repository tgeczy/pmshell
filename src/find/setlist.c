/*
 * SETLIST.C
 *   The settings of Windows as a list that can be searched.
 *
 *   The list is in order of name from the beginning: to sort a thousand
 *   and a half while the user types would be heard as a pause.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "setlist.h"
#include "util.h"

#define LIST_GROW       256
#define LIST_MAX        4000
#define LIST_BYTES      (2 * 1024 * 1024)
#define PIDL_BYTES      (16 * 1024)

/* ---- Filling ---- */

/* The place of a name, or where it would go. TRUE if it is there. */
static BOOL FindPlace(const SETLIST *psl, const WCHAR *pszName, UINT *piPlace)
{
    UINT iFrom = 0, iTo = psl->c;

    while (iFrom < iTo)
    {
        UINT iMiddle = iFrom + (iTo - iFrom) / 2;
        int nOrder = StrCmpLogicalW(psl->pps[iMiddle]->pszName, pszName);

        if (nOrder == 0)
        {
            *piPlace = iMiddle;
            return TRUE;
        }
        if (nOrder < 0)
            iFrom = iMiddle + 1;
        else
            iTo = iMiddle;
    }

    *piPlace = iFrom;
    return FALSE;
}

static BOOL MakeRoom(SETLIST *psl)
{
    SETTING **ppsNew;

    if (psl->c < psl->cAlloc)
        return TRUE;
    if (psl->c >= LIST_MAX)
        return FALSE;

    ppsNew = Mem_Realloc(psl->pps, (psl->cAlloc + LIST_GROW) * sizeof(*ppsNew));
    if (ppsNew == NULL)
        return FALSE;

    psl->pps = ppsNew;
    psl->cAlloc += LIST_GROW;
    return TRUE;
}

/* The line end parts the name from the other words, so there must be none in either. */
static void TakeOutLineEnds(WCHAR *psz)
{
    for (; *psz != L'\0'; psz++)
    {
        if (*psz < L' ')
            *psz = L' ';
    }
}

/* All of it is one piece of memory: the structure, the place in the shell, and the three texts. */
static SETTING *MakeSetting(const WCHAR *pszName, const WCHAR *pszWords, const WCHAR *pszPath, const void *pidl,
    UINT cbPidl, SIZE_T *pcb)
{
    UINT cchName = (UINT)lstrlenW(pszName) + 1;
    UINT cchPath = (UINT)lstrlenW(pszPath) + 1;
    UINT cchFind = cchName + (UINT)lstrlenW(pszWords) + 1;
    UINT cbPlace = (cbPidl + 1) & ~1u;
    SIZE_T cb = sizeof(SETTING) + cbPlace + (SIZE_T)(cchName + cchPath + cchFind) * sizeof(WCHAR);
    SETTING *ps = Mem_Alloc(cb);
    WCHAR *psz;

    if (ps == NULL)
        return NULL;

    if (pidl != NULL)
    {
        CopyMemory(ps + 1, pidl, cbPidl);
        ps->pidl = ps + 1;
    }

    psz = (WCHAR *)((BYTE *)(ps + 1) + cbPlace);
    Str_Copy(psz, cchName, pszName);
    TakeOutLineEnds(psz);
    ps->pszName = psz;

    psz += cchName;
    Str_Copy(psz, cchPath, pszPath);
    ps->pszPath = psz;

    psz += cchPath;
    Str_Copy(psz, cchName, ps->pszName);
    psz[cchName - 1] = L'\n';
    Str_Copy(psz + cchName, cchFind - cchName, pszWords);
    TakeOutLineEnds(psz + cchName);
    CharLowerBuffW(psz, cchFind - 1);
    ps->pszFind = psz;

    *pcb = cb;
    return ps;
}

BOOL SetList_Has(const SETLIST *psl, const WCHAR *pszName)
{
    UINT iPlace;

    return FindPlace(psl, pszName, &iPlace);
}

BOOL SetList_Add(SETLIST *psl, const WCHAR *pszName, const WCHAR *pszWords, const WCHAR *pszPath,
    const void *pidl, UINT cbPidl)
{
    SETTING *ps;
    SIZE_T cb;
    UINT iPlace;

    if (pszName[0] == L'\0' || lstrlenW(pszName) >= SETTING_NAME || lstrlenW(pszWords) >= SETTING_WORDS ||
        pszPath[0] == L'\0' || lstrlenW(pszPath) >= MAX_PATH || cbPidl > PIDL_BYTES || (pidl != NULL && cbPidl == 0))
        return FALSE;

    if (psl->cb >= LIST_BYTES || FindPlace(psl, pszName, &iPlace) || !MakeRoom(psl))
        return FALSE;

    ps = MakeSetting(pszName, pszWords, pszPath, pidl, pidl != NULL ? cbPidl : 0, &cb);
    if (ps == NULL)
        return FALSE;

    MoveMemory(&psl->pps[iPlace + 1], &psl->pps[iPlace], (psl->c - iPlace) * sizeof(*psl->pps));
    psl->pps[iPlace] = ps;
    psl->c++;
    psl->cb += cb;
    return TRUE;
}

void SetList_Free(SETLIST *psl)
{
    UINT i;

    if (psl == NULL)
        return;

    for (i = 0; i < psl->c; i++)
        Mem_Free(psl->pps[i]);
    Mem_Free(psl->pps);
    Mem_Free(psl);
}

const SETTING *SetList_FindByPath(const SETLIST *psl, const WCHAR *pszPath)
{
    UINT i;

    for (i = 0; psl != NULL && i < psl->c; i++)
    {
        if (lstrcmpiW(psl->pps[i]->pszPath, pszPath) == 0)
            return psl->pps[i];
    }
    return NULL;
}

/* ---- Searching ---- */

static BOOL BeginsWith(const WCHAR *psz, const WCHAR *pszWhat, UINT cchWhat)
{
    UINT i;

    for (i = 0; i < cchWhat; i++)
    {
        /* The end of psz is no letter of pszWhat either. */
        if (psz[i] != pszWhat[i])
            return FALSE;
    }
    return TRUE;
}

static BOOL IsWordStart(const WCHAR *pszAll, const WCHAR *psz)
{
    return psz == pszAll || !IsCharAlphaNumericW(psz[-1]);
}

/* TRUE if a word of the whole text begins with it. */
static BOOL HasWord(const WCHAR *pszAll, const WCHAR *pszWord, UINT cchWord)
{
    const WCHAR *psz;

    for (psz = pszAll; *psz != L'\0'; psz++)
    {
        if (*psz == *pszWord && BeginsWith(psz, pszWord, cchWord) && IsWordStart(pszAll, psz))
            return TRUE;
    }
    return FALSE;
}

/* "sound loud" finds a setting that has both words, in whatever order. */
static BOOL HasEveryWord(const WCHAR *pszAll, const WCHAR *pszTyped)
{
    while (*pszTyped != L'\0')
    {
        UINT cch = 0;

        while (pszTyped[cch] != L'\0' && pszTyped[cch] != L' ')
            cch++;
        if (cch > 0 && !HasWord(pszAll, pszTyped, cch))
            return FALSE;

        pszTyped += cch;
        if (*pszTyped == L' ')
            pszTyped++;
    }
    return TRUE;
}

int SetList_Rank(const SETTING *ps, const WCHAR *pszTyped)
{
    UINT cchTyped = (UINT)lstrlenW(pszTyped);
    BOOL fInside = FALSE;
    const WCHAR *psz;

    if (cchTyped == 0)
        return SETRANK_NONE;
    if (BeginsWith(ps->pszFind, pszTyped, cchTyped))
        return 0;

    for (psz = ps->pszFind; *psz != L'\n' && *psz != L'\0'; psz++)
    {
        if (*psz != *pszTyped || !BeginsWith(psz, pszTyped, cchTyped))
            continue;
        if (IsWordStart(ps->pszFind, psz))
            return 1;
        fInside = TRUE;
    }

    /* One letter is somewhere in nearly every setting. */
    if (cchTyped == 1)
        return SETRANK_NONE;
    if (fInside)
        return 2;
    return HasEveryWord(ps->pszFind, pszTyped) ? 3 : SETRANK_NONE;
}
