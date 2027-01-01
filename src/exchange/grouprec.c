/*
 * GROUPREC.C
 *   A program group in memory.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "grouprec.h"
#include "util.h"

#define ROOM_FIRST  16

/* Icons stand some 70 apart; those that were moved by hand are a little above or below each other. */
#define SAME_ROW    30

GROUPREC *GroupRec_New(void)
{
    GROUPREC *pg = Mem_Alloc(sizeof(*pg));

    if (pg != NULL && !GroupRec_Set(&pg->pszTitle, L""))
    {
        Mem_Free(pg);
        pg = NULL;
    }
    return pg;
}

static void FreeItem(GROUPITEM *pi)
{
    Mem_Free(pi->pszLabel);
    Mem_Free(pi->pszCommand);
    Mem_Free(pi->pszFolder);
    Mem_Free(pi->pszIconFile);
    Mem_Free(pi->pszCopy);
    Mem_Free(pi->pbPicture);
}

void GroupRec_Free(GROUPREC *pg)
{
    UINT i;

    if (pg == NULL)
        return;

    for (i = 0; i < pg->cItems; i++)
        FreeItem(&pg->pItems[i]);
    Mem_Free(pg->pItems);
    Mem_Free(pg->pszTitle);
    Mem_Free(pg);
}

BOOL GroupRec_Set(WCHAR **ppsz, const WCHAR *psz)
{
    WCHAR *pszNew = Str_Dup(psz);

    if (pszNew == NULL)
        return FALSE;
    Mem_Free(*ppsz);
    *ppsz = pszNew;
    return TRUE;
}

GROUPITEM *GroupRec_Add(GROUPREC *pg)
{
    GROUPITEM *pi;

    if (pg->cItems == pg->cRoom)
    {
        UINT cRoom = pg->cRoom != 0 ? 2 * pg->cRoom : ROOM_FIRST;
        GROUPITEM *pNew = pg->pItems != NULL ? Mem_Realloc(pg->pItems, cRoom * sizeof(*pNew)) :
            Mem_Alloc(cRoom * sizeof(*pNew));

        if (pNew == NULL)
            return NULL;
        pg->pItems = pNew;
        pg->cRoom = cRoom;
    }

    pi = &pg->pItems[pg->cItems];
    ZeroMemory(pi, sizeof(*pi));
    if (!GroupRec_Set(&pi->pszLabel, L"") || !GroupRec_Set(&pi->pszCommand, L"") ||
        !GroupRec_Set(&pi->pszFolder, L"") || !GroupRec_Set(&pi->pszIconFile, L""))
    {
        FreeItem(pi);
        return NULL;
    }

    pg->cItems++;
    return pi;
}

void GroupRec_DropLast(GROUPREC *pg)
{
    if (pg->cItems > 0)
        FreeItem(&pg->pItems[--pg->cItems]);
}

static BOOL IsEnd(WCHAR ch)
{
    return ch == L'\0' || ch == L' ';
}

const WCHAR *GroupRec_SplitCommand(const WCHAR *pszCommand, WCHAR *pszProgram, UINT cchProgram)
{
    static const WCHAR *const c_apszEnds[] = { L".exe", L".com", L".bat", L".cmd", L".pif" };
    const WCHAR *pszEnd = NULL, *psz;
    UINT i;

    while (*pszCommand == L' ')
        pszCommand++;

    if (*pszCommand == L'"')
    {
        pszEnd = StrChrW(++pszCommand, L'"');
        if (pszEnd == NULL)
            pszEnd = pszCommand + lstrlenW(pszCommand);
        Str_Copy(pszProgram, (UINT)min((UINT_PTR)cchProgram, (UINT_PTR)(pszEnd - pszCommand) + 1), pszCommand);
        return *pszEnd == L'"' ? pszEnd + 1 : pszEnd;
    }

    for (i = 0; i < ARRAYSIZE(c_apszEnds); i++)
    {
        psz = StrStrIW(pszCommand, c_apszEnds[i]);
        if (psz != NULL && IsEnd(psz[4]) && (pszEnd == NULL || psz + 4 < pszEnd))
            pszEnd = psz + 4;
    }
    if (pszEnd == NULL)
        for (pszEnd = pszCommand; !IsEnd(*pszEnd); pszEnd++)
            ;
    Str_Copy(pszProgram, (UINT)min((UINT_PTR)cchProgram, (UINT_PTR)(pszEnd - pszCommand) + 1), pszCommand);
    return pszEnd;
}

BOOL GroupRec_SetCommand(GROUPITEM *pi, const WCHAR *pszProgram, const WCHAR *pszRest)
{
    UINT cch = lstrlenW(pszProgram) + lstrlenW(pszRest) + 3;
    WCHAR *psz = Mem_Alloc(cch * sizeof(WCHAR));
    BOOL fQuoted = StrChrW(pszProgram, L' ') != NULL;

    if (psz == NULL)
        return FALSE;
    Str_Cat(psz, cch, fQuoted ? L"\"" : L"");
    Str_Cat(psz, cch, pszProgram);
    Str_Cat(psz, cch, fQuoted ? L"\"" : L"");
    Str_Cat(psz, cch, pszRest);
    Mem_Free(pi->pszCommand);
    pi->pszCommand = psz;
    return TRUE;
}

BOOL GroupRec_IsSameCommand(const WCHAR *pszCommand, const WCHAR *pszOther)
{
    UINT cch = (UINT)lstrlenW(pszCommand) + 1, cchOther = (UINT)lstrlenW(pszOther) + 1;
    WCHAR *psz = Mem_Alloc((cch + cchOther) * sizeof(WCHAR));
    BOOL fSame = psz != NULL && lstrcmpW(GroupRec_SplitCommand(pszCommand, psz, cch),
        GroupRec_SplitCommand(pszOther, psz + cch, cchOther)) == 0 && lstrcmpW(psz, psz + cch) == 0;

    Mem_Free(psz);
    return fSame;
}

static BOOL IsBefore(const GROUPITEM *pi, const GROUPITEM *piOther, BOOL fByRow)
{
    if (fByRow)
        return pi->uRow != piOther->uRow ? pi->uRow < piOther->uRow : pi->x < piOther->x;
    return pi->y < piOther->y;
}

static void Sort(GROUPREC *pg, BOOL fByRow)
{
    GROUPITEM item;
    UINT i, j;

    for (i = 1; i < pg->cItems; i++)
    {
        item = pg->pItems[i];
        for (j = i; j > 0 && IsBefore(&item, &pg->pItems[j - 1], fByRow); j--)
            pg->pItems[j] = pg->pItems[j - 1];
        pg->pItems[j] = item;
    }
}

void GroupRec_SortByPlace(GROUPREC *pg)
{
    UINT i, uRow = 0;

    Sort(pg, FALSE);
    for (i = 0; i < pg->cItems; i++)
    {
        /* Not by subtracting: the numbers may be any. */
        if (i > 0 && (LONGLONG)pg->pItems[i].y - pg->pItems[i - 1].y >= SAME_ROW)
            uRow++;
        pg->pItems[i].uRow = uRow;
    }
    Sort(pg, TRUE);
}
