/*
 * GROUPSOURCE.C
 *   Finds the old groups in files.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "groupsource.h"
#include "grpread.h"
#include "regtext.h"
#include "util.h"

#define FILE_MOST       0x2000000   /* a .reg file has six bytes for one */
#define LIST_MOST       0x40000     /* PROGMAN.INI with a thousand groups has not a quarter of it */
#define FOUND_MOST      1000
#define ORDER_MOST      1000

/* NULL if it cannot be read; an empty one is no group. */
static BYTE *ReadAll(const WCHAR *pszFile, UINT *pcb)
{
    HANDLE hFile = CreateFileW(pszFile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD cb, cbRead = 0;
    BYTE *pb = NULL;

    *pcb = 0;
    if (hFile == INVALID_HANDLE_VALUE)
        return NULL;

    cb = GetFileSize(hFile, NULL);
    if (cb != 0 && cb <= FILE_MOST)
        pb = Mem_Alloc(cb + 1);         /* text ends with a zero then */
    if (pb != NULL && (!ReadFile(hFile, pb, cb, &cbRead, NULL) || cbRead != cb))
    {
        Mem_Free(pb);
        pb = NULL;
    }
    CloseHandle(hFile);
    *pcb = pb != NULL ? cb : 0;
    return pb;
}

BOOL GroupSource_AddBytes(GROUPSOURCE *ps, const WCHAR *pszName, BYTE *pb, UINT cb, BOOL fShared)
{
    GROUPFOUND *pf;

    if (ps->cFound >= FOUND_MOST)
    {
        ps->fMore = TRUE;
        Mem_Free(pb);
        return TRUE;
    }
    if (ps->cFound == ps->cRoom)
    {
        UINT cRoom = ps->cRoom != 0 ? 2 * ps->cRoom : 16;
        GROUPFOUND *pNew = Mem_Realloc(ps->pFound, cRoom * sizeof(*pNew));

        if (pNew == NULL)
        {
            Mem_Free(pb);
            return FALSE;
        }
        ps->pFound = pNew;
        ps->cRoom = cRoom;
    }

    pf = &ps->pFound[ps->cFound++];
    ZeroMemory(pf, sizeof(*pf));
    Str_Copy(pf->szFile, ARRAYSIZE(pf->szFile), pszName);
    pf->fShared = fShared;
    pf->pb = pb;
    pf->cb = cb;
    pf->nResult = GRP_NOTONE;
    return TRUE;
}

BOOL GroupSource_IsFull(const GROUPSOURCE *ps)
{
    return ps->cFound >= FOUND_MOST;
}

BOOL GroupSource_AddReady(GROUPSOURCE *ps, GROUPREC *pg)
{
    UINT cWas = ps->cFound;

    if (!GroupSource_AddBytes(ps, pg->pszTitle, NULL, 0, FALSE) || ps->cFound == cWas)
    {
        GroupRec_Free(pg);
        return ps->cFound >= FOUND_MOST;
    }
    ps->pFound[cWas].pg = pg;
    ps->pFound[cWas].fReady = TRUE;
    ps->pFound[cWas].nResult = GRP_READ;
    return TRUE;
}

/* ---- PROGMAN.INI ---- */

/* The line at *ppsz without the blanks around it, and *ppsz goes to the next. FALSE at the end. */
static BOOL NextLine(const char **ppsz, char *pszOut, int cch)
{
    const char *psz = *ppsz;
    int cchLine;

    if (*psz == '\0')
        return FALSE;
    cchLine = StrCSpnA(psz, "\r\n");
    lstrcpynA(pszOut, psz, min(cchLine + 1, cch));
    StrTrimA(pszOut, " \t");
    psz += cchLine;
    while (*psz == '\r' || *psz == '\n')
        psz++;
    *ppsz = psz;
    return TRUE;
}

/* The value of this key in this section; "" if there is none. Windows would read its own PROGMAN.INI from elsewhere. */
static void GetValue(const char *pszText, const char *pszSection, const char *pszKey, char *pszOut, int cch)
{
    char szLine[MAX_PATH + 32];
    BOOL fIn = FALSE;
    int cchKey = lstrlenA(pszKey);

    pszOut[0] = '\0';
    while (NextLine(&pszText, szLine, sizeof(szLine)))
    {
        if (szLine[0] == '[')
            fIn = lstrcmpiA(szLine, pszSection) == 0;
        else if (fIn && StrCmpNIA(szLine, pszKey, cchKey) == 0)
        {
            char *psz = szLine + cchKey;

            StrTrimA(psz, " \t");
            if (*psz != '=')
                continue;
            StrTrimA(++psz, " \t");
            lstrcpynA(pszOut, psz, cch);
            return;
        }
    }
}

/* Group 3 of it, from the folder of the list. */
static BOOL AddListed(GROUPSOURCE *ps, const WCHAR *pszList, const char *pszText, UINT uNumber)
{
    WCHAR szListed[MAX_PATH], szFile[MAX_PATH];
    char szKey[16], sz[MAX_PATH];
    BYTE *pb;
    UINT cb;

    wnsprintfA(szKey, sizeof(szKey), "Group%u", uNumber);
    GetValue(pszText, "[Groups]", szKey, sz, sizeof(sz));
    if (sz[0] == '\0' || !MultiByteToWideChar(CP_ACP, 0, sz, -1, szListed, ARRAYSIZE(szListed)))
        return TRUE;

    Str_Copy(szFile, ARRAYSIZE(szFile), pszList);
    PathRemoveFileSpecW(szFile);
    if (!Path_Join(szFile, ARRAYSIZE(szFile), szFile, PathFindFileNameW(szListed)))
        return TRUE;
    pb = ReadAll(szFile, &cb);
    return GroupSource_AddBytes(ps, szFile, pb, cb, FALSE);     /* also if it is missing: that is told */
}

static BOOL AddList(GROUPSOURCE *ps, const WCHAR *pszFile, const char *pszText)
{
    BYTE afDone[ORDER_MOST + 1];
    char szOrder[512], *psz = szOrder;
    BOOL fDone = TRUE;
    UINT i;

    ZeroMemory(afDone, sizeof(afDone));
    GetValue(pszText, "[Settings]", "Order", szOrder, sizeof(szOrder));
    while (fDone && *psz != '\0')
    {
        int n = StrToIntA(psz);

        if (n > 0 && n <= ORDER_MOST && !afDone[n])
        {
            afDone[n] = TRUE;
            fDone = AddListed(ps, pszFile, pszText, (UINT)n);
        }
        psz += StrCSpnA(psz, " ");
        psz += StrSpnA(psz, " ");
    }
    for (i = 1; fDone && i <= ORDER_MOST; i++)
        if (!afDone[i])
            fDone = AddListed(ps, pszFile, pszText, i);
    return fDone;
}

/* ---- For the others ---- */

BOOL GroupSource_Add(GROUPSOURCE *ps, const WCHAR *pszFile)
{
    char szTry[8];
    UINT cb;
    BYTE *pb;
    BOOL fDone;

    if (ps->cFound >= FOUND_MOST)
    {
        ps->fMore = TRUE;
        return TRUE;
    }
    pb = ReadAll(pszFile, &cb);

    if (pb != NULL && RegText_IsOne(pb, cb))
    {
        fDone = RegText_AddGroups(ps, pb, cb);
        Mem_Free(pb);
        return fDone;
    }

    /* A list is known by what is in it, whatever its name is. */
    if (pb != NULL && pb[0] != 'P' && cb <= LIST_MOST)
    {
        GetValue((const char *)pb, "[Settings]", "Window", szTry, sizeof(szTry));
        if (szTry[0] == '\0')
            GetValue((const char *)pb, "[Groups]", "Group1", szTry, sizeof(szTry));
        if (szTry[0] != '\0')
        {
            fDone = AddList(ps, pszFile, (const char *)pb);
            Mem_Free(pb);
            return fDone;
        }
    }
    return GroupSource_AddBytes(ps, pszFile, pb, cb, FALSE);
}

UINT GroupSource_Read(GROUPSOURCE *ps, UINT uCodePage)
{
    UINT i, c = 0;

    for (i = 0; i < ps->cFound; i++)
    {
        GROUPFOUND *pf = &ps->pFound[i];

        if (pf->fReady)
        {
            c++;
            continue;
        }
        GroupRec_Free(pf->pg);
        pf->pg = NULL;
        if (pf->pb != NULL)
            pf->nResult = GrpRead(pf->pb, pf->cb, uCodePage, &pf->pg);
        if (pf->pg == NULL)
            continue;
        GroupRec_SortByPlace(pf->pg);
        c++;
    }
    return c;
}

BOOL GroupSource_HasCodePage(const GROUPSOURCE *ps)
{
    UINT i;

    for (i = 0; i < ps->cFound; i++)
        if (ps->pFound[i].pg != NULL && !ps->pFound[i].fReady && !GrpRead_IsUnicode(ps->pFound[i].pb, ps->pFound[i].cb))
            return TRUE;
    return FALSE;
}

void GroupSource_Free(GROUPSOURCE *ps)
{
    UINT i;

    for (i = 0; i < ps->cFound; i++)
    {
        GroupRec_Free(ps->pFound[i].pg);
        Mem_Free(ps->pFound[i].pb);
    }
    Mem_Free(ps->pFound);
    ZeroMemory(ps, sizeof(*ps));
}
