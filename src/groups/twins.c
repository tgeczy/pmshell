/*
 * TWINS.C
 *   What the groups hold already.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "twins.h"
#include "model.h"
#include "shortcut.h"
#include "util.h"

#define ARGS_CCH    1024

typedef struct TWINLINE {
    WCHAR *pszProgram;
    WCHAR *pszArgs;
    const PMITEM  *pi;
    const PMGROUP *pg;
} TWINLINE;

struct TWINS {
    UINT     cLines;
    TWINLINE aLines[1];
};

static void Fill(TWIN *pOut, const PMGROUP *pg, const PMITEM *pi)
{
    Str_Copy(pOut->szItem, ARRAYSIZE(pOut->szItem), pi->pszName);
    Str_Copy(pOut->szGroup, ARRAYSIZE(pOut->szGroup), pg->pszName);
}

/* The next item that is a file, from the one after piGroup and piItem; FALSE after the last one. */
static BOOL NextFile(UINT *piGroup, int *piItem)
{
    for (; *piGroup < Model_CountAll(); (*piGroup)++, *piItem = -1)
    {
        const PMGROUP *pg = Model_GetAny(*piGroup);

        while (!pg->fApps && ++*piItem < (int)pg->cItems)
        {
            if (!pg->pItems[*piItem].fPlace)
                return TRUE;
        }
    }
    return FALSE;
}

TWINS *Twins_Read(void)
{
    WCHAR szProgram[MAX_PATH];
    WCHAR *pszArgs = Mem_Alloc(ARGS_CCH * sizeof(WCHAR));
    TWINS *pTwins;
    UINT cItems = 0;
    UINT iGroup = 0;
    int iItem = -1;

    while (NextFile(&iGroup, &iItem))
        cItems++;

    pTwins = Mem_Alloc(sizeof(*pTwins) + cItems * sizeof(TWINLINE));
    if (pTwins == NULL || pszArgs == NULL)
    {
        Mem_Free(pszArgs);
        Mem_Free(pTwins);
        return NULL;
    }

    iGroup = 0;
    iItem = -1;
    while (NextFile(&iGroup, &iItem))
    {
        TWINLINE *pLine = &pTwins->aLines[pTwins->cLines];

        pLine->pg = Model_GetAny(iGroup);
        pLine->pi = &pLine->pg->pItems[iItem];
        if (!Shortcut_GetProgram(pLine->pi->pszPath, szProgram, ARRAYSIZE(szProgram), pszArgs, ARGS_CCH))
            continue;
        pLine->pszProgram = Str_Dup(szProgram);
        pLine->pszArgs = Str_Dup(pszArgs);
        pTwins->cLines++;
    }

    Mem_Free(pszArgs);
    return pTwins;
}

void Twins_Free(TWINS *pTwins)
{
    UINT i;

    for (i = 0; pTwins != NULL && i < pTwins->cLines; i++)
    {
        Mem_Free(pTwins->aLines[i].pszProgram);
        Mem_Free(pTwins->aLines[i].pszArgs);
    }
    Mem_Free(pTwins);
}

BOOL Twins_FindProgram(const TWINS *pTwins, const WCHAR *pszProgram, const WCHAR *pszArgs, TWIN *pOut)
{
    UINT i;

    for (i = 0; pTwins != NULL && i < pTwins->cLines; i++)
    {
        const TWINLINE *pLine = &pTwins->aLines[i];

        if (pLine->pszProgram == NULL || pLine->pszArgs == NULL || lstrcmpiW(pLine->pszProgram, pszProgram) != 0 ||
            lstrcmpW(pLine->pszArgs, pszArgs) != 0)
            continue;
        Fill(pOut, pLine->pg, pLine->pi);
        return TRUE;
    }
    return FALSE;
}

BOOL Twins_FindKey(WORD wKey, TWIN *pOut)
{
    UINT iGroup = 0;
    int iItem = -1;

    while (NextFile(&iGroup, &iItem))
    {
        const PMGROUP *pg = Model_GetAny(iGroup);

        if (Shortcut_ReadKey(pg->pItems[iItem].pszPath) != wKey)
            continue;
        Fill(pOut, pg, &pg->pItems[iItem]);
        return TRUE;
    }
    return FALSE;
}
