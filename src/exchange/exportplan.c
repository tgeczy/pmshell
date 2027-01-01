/*
 * EXPORTPLAN.C
 *   What an export will do, and does.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "exportplan.h"
#include "groupfolder.h"
#include "groupsource.h"
#include "grpwrite.h"
#include "oldicon.h"
#include "regtext.h"
#include "safename.h"
#include "shortcut.h"
#include "util.h"

#define PARTS_MOST      200
#define CATALOG_MOST    40          /* groups of one Program Manager of Windows 3.1 */
#define LEFT_CCH        4096        /* for the names of what stays behind */

static const GRPFORMAT c_formatReg = { TRUE, 0, REGGROUP_MOST };
static const GRPFORMAT c_formatGrp = { FALSE, 1252, 0xFFF0 };

static const GRPFORMAT *FormatOf(const EXPORTPLAN *pPlan)
{
    return pPlan->nFormat == EXPORT_REG ? &c_formatReg : &c_formatGrp;
}

/* ---- The groups ---- */

void Export_Free(EXPORTPLAN *pPlan)
{
    UINT i;

    for (i = 0; i < pPlan->cGroups; i++)
    {
        Mem_Free(pPlan->pGroups[i].pszRel);
        Mem_Free(pPlan->pGroups[i].pszName);
        GroupRec_Free(pPlan->pGroups[i].pg);
        Mem_Free(pPlan->pGroups[i].pbTaken);
    }
    Mem_Free(pPlan->pGroups);
    Mem_Free(pPlan->pszLeft);
    ZeroMemory(pPlan, sizeof(*pPlan));
}

BOOL Export_Begin(EXPORTPLAN *pPlan, const PMGROUP *pgCurrent)
{
    UINT i;

    Export_Free(pPlan);
    pPlan->fOneFile = TRUE;
    pPlan->pGroups = Mem_Alloc((Model_CountAll() + 1) * sizeof(*pPlan->pGroups));
    pPlan->pszLeft = Mem_Alloc(LEFT_CCH * sizeof(WCHAR));
    if (pPlan->pGroups == NULL || pPlan->pszLeft == NULL)
        return FALSE;
    for (i = 0; i < Model_CountAll(); i++)
    {
        const PMGROUP *pg = Model_GetAny(i);
        EXPORTGROUP *pe = &pPlan->pGroups[pPlan->cGroups];

        if (pg->fDesktop || pg->fApps || pg->fResults)
            continue;
        pe->pszRel = Str_Dup(pg->pszRel);
        pe->pszName = Str_Dup(pg->pszName);
        pe->fTake = pg == pgCurrent;
        pPlan->cGroups++;
        if (pe->pszRel == NULL || pe->pszName == NULL)
            return FALSE;
    }
    return pPlan->cGroups > 0;
}

UINT Export_CountTaken(const EXPORTPLAN *pPlan)
{
    UINT i, c = 0;

    for (i = 0; i < pPlan->cGroups; i++)
        c += pPlan->pGroups[i].fTake ? 1 : 0;
    return c;
}

/* ---- The items ---- */

/* Each part no longer than 8 and 3 letters, and no space: what MS-DOS has names for. */
static BOOL IsShortPath(const WCHAR *psz)
{
    UINT cchPart = 0, cchEnd = 0;
    BOOL fEnd = FALSE;

    for (; *psz != L'\0'; psz++)
    {
        if (*psz == L'\\')
        {
            cchPart = cchEnd = 0;
            fEnd = FALSE;
        }
        else if (*psz == L'.')
        {
            if (fEnd)
                return FALSE;
            fEnd = TRUE;
        }
        else if (*psz == L' ' || *psz > 0x7E || (fEnd ? ++cchEnd > 3 : ++cchPart > 8))
            return FALSE;
    }
    return TRUE;
}

/* It stays behind, and one wants to know which it was. */
static void Leave(EXPORTPLAN *pPlan, UINT *pcWhy, const PMGROUP *pg, const PMITEM *pItem)
{
    WCHAR sz[2 * MAX_PATH + 8];

    (*pcWhy)++;
    wnsprintfW(sz, ARRAYSIZE(sz), L"%s, %s\r\n", pItem->pszName, pg->pszName);
    if (lstrlenW(pPlan->pszLeft) + lstrlenW(sz) >= LEFT_CCH)
        return;
    Str_Cat(pPlan->pszLeft, LEFT_CCH, sz);
    pPlan->cNamed++;
}

/* One item, or a count of why it stays behind. FALSE only without memory. */
static BOOL ReadItem(EXPORTPLAN *pPlan, const PMGROUP *pgFrom, GROUPREC *pg, const PMITEM *pItem, SHORTCUTDATA *pData)
{
    WCHAR szProgram[2 * MAX_PATH], szText[2 * MAX_PATH], *pszRest;
    GROUPITEM *pi;
    int nCheck;
    BOOL fSet;

    if (pItem->fPlace || !Shortcut_Read(pItem->pszPath, pData) || !Path_Expand(pData->szProgram, szProgram, ARRAYSIZE(szProgram)) ||
        szProgram[0] == L'\0' || PathIsRelativeW(szProgram))
    {
        Leave(pPlan, &pPlan->cNoProgram, pgFrom, pItem);
        return TRUE;
    }

    pi = GroupRec_Add(pg);
    pszRest = Mem_Alloc((ARRAYSIZE(pData->szArgs) + 1) * sizeof(WCHAR));
    if (pi == NULL || pszRest == NULL)
    {
        Mem_Free(pszRest);
        return FALSE;
    }
    Str_Cat(pszRest, ARRAYSIZE(pData->szArgs) + 1, pData->szArgs[0] != L'\0' ? L" " : L"");
    Str_Cat(pszRest, ARRAYSIZE(pData->szArgs) + 1, pData->szArgs);
    fSet = GroupRec_Set(&pi->pszLabel, pItem->pszName) && GroupRec_SetCommand(pi, szProgram, pszRest);
    Mem_Free(pszRest);
    if (!Path_Expand(pData->szFolder, szText, ARRAYSIZE(szText)))
        szText[0] = L'\0';
    fSet = fSet && GroupRec_Set(&pi->pszFolder, szText);

    /* Without one it has that of its program; the old ones have no numbers below 0. */
    if (!Path_Expand(pData->szIconFile, szText, ARRAYSIZE(szText)) || szText[0] == L'\0')
        Str_Copy(szText, ARRAYSIZE(szText), szProgram);
    fSet = fSet && GroupRec_Set(&pi->pszIconFile, szText);
    if (!fSet)
        return FALSE;
    pi->iIcon = max(pData->iIcon, 0);
    if (pPlan->nFormat == EXPORT_REG)
        pi->pbPicture = Mem_Alloc(OLDICON_CB);
    if (pi->pbPicture != NULL && !OldIcon_Make(szText, pData->szIconFile[0] != L'\0' ? pData->iIcon : 0, pi->pbPicture))
    {
        Mem_Free(pi->pbPicture);
        pi->pbPicture = NULL;
    }
    pi->wKey = pData->wKey;
    pi->fMinimized = pData->fMinimized;

    nCheck = GrpWrite_CheckItem(pi, FormatOf(pPlan));
    if (nCheck != GRPITEM_FITS)
    {
        GroupRec_DropLast(pg);
        Leave(pPlan, nCheck == GRPITEM_LETTERS ? &pPlan->cLetters : &pPlan->cLong, pgFrom, pItem);
        return TRUE;
    }
    pPlan->cLongNames += pPlan->nFormat == EXPORT_GRP && !IsShortPath(szProgram);
    pPlan->cItems++;
    return TRUE;
}

/* How many old groups it takes. Measured with the longest name it may get, so that each has room for its own. */
static UINT CountParts(EXPORTPLAN *pPlan, EXPORTGROUP *pe)
{
    WCHAR szName[MAX_PATH];
    UINT iFirst = 0, cParts = 0, cb, cTaken, cPlain;

    Mem_Free(pe->pbTaken);
    pe->pbTaken = Mem_Alloc(PARTS_MOST);
    if (pe->pbTaken == NULL)
        return 0;
    wnsprintfW(szName, ARRAYSIZE(szName), L"%.130s (10000)", pe->pszName);
    do
    {
        BYTE *pb = GrpWrite(pe->pg, szName, iFirst, 0, FormatOf(pPlan), &cb, &cTaken, &cPlain);

        if (pb == NULL)
            return 0;
        Mem_Free(pb);
        pe->pbTaken[cParts++] = (BYTE)cTaken;
        pPlan->cPlain += cPlain;
        iFirst += cTaken;
    } while (iFirst < pe->pg->cItems && cTaken > 0 && cParts < PARTS_MOST);
    return cParts;
}

BOOL Export_Read(EXPORTPLAN *pPlan)
{
    SHORTCUTDATA *pData = Mem_Alloc(sizeof(*pData));
    BOOL fDone = pData != NULL;
    UINT i, j;

    pPlan->cItems = pPlan->cNoProgram = pPlan->cLetters = pPlan->cLong = pPlan->cLongNames = 0;
    pPlan->cNamed = pPlan->cPlain = pPlan->cTitles = 0;
    pPlan->pszLeft[0] = L'\0';
    for (i = 0; fDone && i < pPlan->cGroups; i++)
    {
        EXPORTGROUP *pe = &pPlan->pGroups[i];
        const PMGROUP *pg = Model_FindAny(pe->pszRel);

        GroupRec_Free(pe->pg);
        pe->pg = NULL;
        pe->cParts = 1;
        if (!pe->fTake || pg == NULL)
            continue;
        pe->pg = GroupRec_New();
        fDone = pe->pg != NULL && GroupRec_Set(&pe->pg->pszTitle, pe->pszName);
        if (pPlan->nFormat == EXPORT_FOLDER)
        {
            for (j = 0; j < pg->cItems; j++)
                if (pg->pItems[j].fPlace || PathIsDirectoryW(pg->pItems[j].pszPath))
                    Leave(pPlan, &pPlan->cNoProgram, pg, &pg->pItems[j]);
                else
                    pPlan->cItems++;
            continue;
        }
        pPlan->cTitles += !GrpWrite_HasLetters(pe->pszName, FormatOf(pPlan));
        for (j = 0; fDone && j < pg->cItems; j++)
            fDone = ReadItem(pPlan, pg, pe->pg, &pg->pItems[j], pData);
        if (fDone)
            pe->cParts = CountParts(pPlan, pe);
        fDone = fDone && pe->cParts > 0;
    }
    Mem_Free(pData);
    return fDone;
}

/* ---- In sentences ---- */

static void Line(WCHAR *pszOut, UINT cchOut, const WCHAR *psz)
{
    Str_Cat(pszOut, cchOut, psz);
    Str_Cat(pszOut, cchOut, L"\r\n");
}

/* The words for one, or those for many with the number. Nothing for 0. */
static void Say(WCHAR *pszOut, UINT cchOut, UINT idsOne, UINT c)
{
    WCHAR sz[320];

    if (c == 0)
        return;
    wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(c == 1 ? idsOne : idsOne + 1), c);
    Line(pszOut, cchOut, sz);
}

static UINT CountParts_All(const EXPORTPLAN *pPlan)
{
    UINT i, c = 0;

    for (i = 0; i < pPlan->cGroups; i++)
        c += pPlan->pGroups[i].fTake ? pPlan->pGroups[i].cParts : 0;
    return c;
}

/* At the end, as there may be many. */
static void SayLeft(const EXPORTPLAN *pPlan, WCHAR *pszOut, UINT cchOut)
{
    UINT c = pPlan->cNoProgram + pPlan->cLetters + pPlan->cLong;

    if (c == 0)
        return;
    Line(pszOut, cchOut, L"");
    Line(pszOut, cchOut, Str_Load(IDS_EXPORT_LEFT));
    Str_Cat(pszOut, cchOut, pPlan->pszLeft);
    Say(pszOut, cchOut, IDS_EXPORT_MORELEFT, c - pPlan->cNamed);
}

void Export_Describe(const EXPORTPLAN *pPlan, WCHAR *pszOut, UINT cchOut)
{
    WCHAR sz[MAX_PATH + 128];
    int cchBefore;
    UINT i;

    pszOut[0] = L'\0';
    Say(pszOut, cchOut, IDS_EXPORT_GROUPS, Export_CountTaken(pPlan));
    Say(pszOut, cchOut, IDS_PLAN_ALLITEMS, pPlan->cItems);
    wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(IDS_EXPORT_INTO), pPlan->szFolder);
    Line(pszOut, cchOut, sz);
    Line(pszOut, cchOut, L"");
    cchBefore = lstrlenW(pszOut);

    Say(pszOut, cchOut, IDS_EXPORT_NOPROGRAM, pPlan->cNoProgram);
    Say(pszOut, cchOut, IDS_EXPORT_LETTERS, pPlan->cLetters);
    Say(pszOut, cchOut, IDS_EXPORT_LONG, pPlan->cLong);
    Say(pszOut, cchOut, IDS_EXPORT_LONGNAMES, pPlan->cLongNames);
    Say(pszOut, cchOut, IDS_EXPORT_PLAIN, pPlan->cPlain);
    Say(pszOut, cchOut, IDS_EXPORT_TITLES, pPlan->cTitles);
    for (i = 0; i < pPlan->cGroups; i++)
    {
        if (!pPlan->pGroups[i].fTake || pPlan->pGroups[i].cParts < 2)
            continue;
        wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(IDS_EXPORT_PARTS), pPlan->pGroups[i].pszName, pPlan->pGroups[i].cParts);
        Line(pszOut, cchOut, sz);
    }
    if (pPlan->nFormat == EXPORT_GRP && CountParts_All(pPlan) > CATALOG_MOST)
        Line(pszOut, cchOut, Str_Load(IDS_EXPORT_CATALOG));
    if (lstrlenW(pszOut) != cchBefore)
        Line(pszOut, cchOut, L"");
    Line(pszOut, cchOut, Str_Load(IDS_EXPORT_HOW + pPlan->nFormat));
    Line(pszOut, cchOut, L"");
    Line(pszOut, cchOut, Str_Load(IDS_EXPORT_NOTYET));
    SayLeft(pPlan, pszOut, cchOut);
}

void Export_DescribeDone(const EXPORTPLAN *pPlan, const EXPORTDONE *pDone, WCHAR *pszOut, UINT cchOut)
{
    WCHAR sz[MAX_PATH + 128];

    pszOut[0] = L'\0';
    if (!pDone->fDone)
    {
        Line(pszOut, cchOut, Str_Load(IDS_EXPORT_FAILED));
        if (pDone->szFolder[0] == L'\0')
            return;
    }
    Say(pszOut, cchOut, IDS_EXPORT_GROUPSDONE, pDone->cGroups);
    Say(pszOut, cchOut, IDS_EXPORT_ITEMSDONE, pDone->cItems);
    wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(IDS_EXPORT_WHERE), pDone->szFolder);
    Line(pszOut, cchOut, sz);
    if (pDone->fDone)
    {
        Line(pszOut, cchOut, L"");
        Line(pszOut, cchOut, Str_Load(IDS_EXPORT_HOW + pPlan->nFormat));
        SayLeft(pPlan, pszOut, cchOut);
    }
}

/* ---- Doing it ---- */

/* "PMShell Groups", or with a number if there is one. */
static BOOL MakeNewFolder(const WCHAR *pszParent, WCHAR *pszOut)
{
    WCHAR szName[80];
    UINT n;

    for (n = 1; n < 1000; n++)
    {
        wnsprintfW(szName, ARRAYSIZE(szName), n == 1 ? L"%s" : L"%s (%u)", Str_Load(IDS_EXPORT_FOLDERNAME), n);
        if (!Path_Join(pszOut, MAX_PATH, pszParent, szName))
            break;
        if (CreateDirectoryW(pszOut, NULL))
            return TRUE;
        if (GetLastError() != ERROR_ALREADY_EXISTS)
            break;
    }
    pszOut[0] = L'\0';
    return FALSE;
}

/* The old groups know each other by their names: two with the same would be one. */
static BOOL IsNameUsed(const EXPORTPLAN *pPlan, UINT iGroup, UINT iPart, const WCHAR *pszName)
{
    UINT i;

    for (i = 0; i < pPlan->cGroups; i++)
        if (i != iGroup && (iPart > 0 || i < iGroup) && pPlan->pGroups[i].fTake &&
            lstrcmpiW(pPlan->pGroups[i].pszName, pszName) == 0)
            return TRUE;
    return FALSE;
}

/* One old group of it, with its name: "Games", "Games (2)". *pn is the number of the last one, 1 before the first. */
static void NamePart(const EXPORTPLAN *pPlan, UINT iGroup, UINT iPart, UINT *pn, WCHAR *pszOut, UINT cch)
{
    WCHAR szName[MAX_PATH / 2];

    Str_Copy(szName, ARRAYSIZE(szName), pPlan->pGroups[iGroup].pszName);
    Str_Copy(pszOut, cch, szName);
    if (iPart > 0 || IsNameUsed(pPlan, iGroup, iPart, szName))
        do
            wnsprintfW(pszOut, cch, L"%s (%u)", szName, ++*pn);
        while (IsNameUsed(pPlan, iGroup, 1, pszOut) && *pn < 10000);
}

static BOOL WriteBytes(const WCHAR *pszFile, const BYTE *pb, UINT cb)
{
    HANDLE hFile = CreateFileW(pszFile, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD cbDone = 0;
    BOOL fDone;

    if (hFile == INVALID_HANDLE_VALUE)
        return FALSE;
    fDone = WriteFile(hFile, pb, cb, &cbDone, NULL) && cbDone == cb;
    CloseHandle(hFile);
    return fDone;
}

/* A name of MS-DOS that is not there yet: GAMES.GRP, GAMES2.GRP. */
static BOOL MakeShortName(const WCHAR *pszFolder, const WCHAR *pszName, WCHAR *pszOut, WCHAR *pszFile)
{
    WCHAR szStem[9], szNumber[8], szWhole[24], szSafe[24];
    UINT i, c = 0, n;

    for (i = 0; pszName[i] != L'\0' && c < 8; i++)
    {
        WCHAR ch = pszName[i];

        if ((ch >= L'0' && ch <= L'9') || (ch >= L'A' && ch <= L'Z'))
            szStem[c++] = ch;
        else if (ch >= L'a' && ch <= L'z')
            szStem[c++] = (WCHAR)(ch - 0x20);
    }
    szStem[c] = L'\0';
    SafeName_Make(szStem, ARRAYSIZE(szStem));           /* CON and the like */
    if (c == 0)
        Str_Copy(szStem, ARRAYSIZE(szStem), L"GROUP");

    for (n = 1; n < 1000; n++)
    {
        wnsprintfW(szNumber, ARRAYSIZE(szNumber), n == 1 ? L"" : L"%u", n);
        szStem[min(lstrlenW(szStem), 8 - lstrlenW(szNumber))] = L'\0';

        /* "LPT2" is a printer, in any folder. */
        wnsprintfW(szWhole, ARRAYSIZE(szWhole), L"%s%s", szStem, szNumber);
        Str_Copy(szSafe, ARRAYSIZE(szSafe), szWhole);
        SafeName_Make(szSafe, ARRAYSIZE(szSafe));
        if (n > 1 && lstrcmpW(szSafe, szWhole) != 0)
            continue;
        wnsprintfW(pszOut, 16, L"%s%s.GRP", szStem, szNumber);
        if (!Path_Join(pszFile, MAX_PATH, pszFolder, pszOut))
            return FALSE;
        if (!PathFileExistsW(pszFile))
            return TRUE;
    }
    return FALSE;
}

/* Each part as a file, and the list of all as Program Manager has it. */
static BOOL WriteGrp(const EXPORTPLAN *pPlan, EXPORTDONE *pDone)
{
    WCHAR szName[MAX_PATH], szShort[16], szFile[MAX_PATH], szList[MAX_PATH], szKey[16];
    UINT i, iPart, iFirst, cb, cTaken, nGroup = 0, nName;
    BOOL fDone = Path_Join(szList, ARRAYSIZE(szList), pDone->szFolder, L"PROGMAN.INI");

    for (i = 0; fDone && i < pPlan->cGroups; i++)
    {
        const EXPORTGROUP *pe = &pPlan->pGroups[i];

        nName = 1;
        for (iPart = iFirst = 0; fDone && pe->pg != NULL && iPart < pe->cParts; iPart++, iFirst += cTaken)
        {
            BYTE *pb;

            NamePart(pPlan, i, iPart, &nName, szName, ARRAYSIZE(szName));
            pb = GrpWrite(pe->pg, szName, iFirst, pe->pbTaken[iPart], &c_formatGrp, &cb, &cTaken, NULL);
            fDone = pb != NULL && MakeShortName(pDone->szFolder, pe->pszName, szShort, szFile) && WriteBytes(szFile, pb, cb);
            Mem_Free(pb);
            wnsprintfW(szKey, ARRAYSIZE(szKey), L"Group%u", ++nGroup);
            fDone = fDone && WritePrivateProfileStringW(L"Groups", szKey, szShort, szList);
            pDone->cFiles++;
        }
    }
    WritePrivateProfileStringW(NULL, NULL, NULL, szList);
    return fDone;
}

static BOOL WriteReg(const EXPORTPLAN *pPlan, EXPORTDONE *pDone)
{
    UINT i, iPart, iFirst, cTaken, c = 0, cParts = CountParts_All(pPlan);
    UINT uNumber = 1000 + GetTickCount() / 1000 % 8000;     /* so that two exports are not likely to have the same */
    REGGROUP *pParts = Mem_Alloc((cParts + 1) * sizeof(*pParts));
    WCHAR szName[MAX_PATH], szFile[MAX_PATH];
    BOOL fDone = pParts != NULL;

    for (i = 0; fDone && i < pPlan->cGroups; i++)
    {
        const EXPORTGROUP *pe = &pPlan->pGroups[i];
        UINT cBefore = c, nName = 1, iOther;

        for (iPart = iFirst = 0; fDone && pe->pg != NULL && iPart < pe->cParts && c < cParts; iPart++, iFirst += cTaken)
        {
            /* Names that are cut short, or two groups with the same, may meet here all the same. */
            NamePart(pPlan, i, iPart, &nName, pParts[c].szName, ARRAYSIZE(pParts[c].szName));
            for (iOther = 0; iOther < c && nName < 10000; iOther++)
                if (lstrcmpiW(pParts[iOther].szName, pParts[c].szName) == 0)
                {
                    NamePart(pPlan, i, 1, &nName, pParts[c].szName, ARRAYSIZE(pParts[c].szName));
                    iOther = (UINT)-1;
                }
            pParts[c].pb = GrpWrite(pe->pg, pParts[c].szName, iFirst, pe->pbTaken[iPart], &c_formatReg,
                &pParts[c].cb, &cTaken, NULL);
            fDone = pParts[c++].pb != NULL;
        }
        if (fDone && !pPlan->fOneFile && c > cBefore)
        {
            Str_Copy(szName, ARRAYSIZE(szName) - 8, pe->pszName);
            SafeName_Make(szName, ARRAYSIZE(szName) - 8);
            Str_Cat(szName, ARRAYSIZE(szName), L".reg");
            fDone = Path_Join(szFile, ARRAYSIZE(szFile), pDone->szFolder, szName) &&
                RegText_Write(szFile, pParts + cBefore, c - cBefore, uNumber + cBefore);
            pDone->cFiles++;
        }
    }
    if (fDone && pPlan->fOneFile)
    {
        fDone = Path_Join(szFile, ARRAYSIZE(szFile), pDone->szFolder, L"PMShell Groups.reg") &&
            RegText_Write(szFile, pParts, c, uNumber);
        pDone->cFiles++;
    }
    for (i = 0; pParts != NULL && i < c; i++)
        Mem_Free(pParts[i].pb);
    Mem_Free(pParts);
    return fDone;
}

static BOOL WriteFolders(const EXPORTPLAN *pPlan, EXPORTDONE *pDone)
{
    UINT i, cLeft, cLeftAll = 0;
    BOOL fDone = TRUE;

    for (i = 0; fDone && i < pPlan->cGroups; i++)
    {
        const PMGROUP *pg = pPlan->pGroups[i].fTake ? Model_FindAny(pPlan->pGroups[i].pszRel) : NULL;

        if (pg == NULL)
            continue;
        fDone = GroupFolder_Write(pg, pDone->szFolder, &cLeft);
        cLeftAll += cLeft;
    }
    return fDone && cLeftAll == pPlan->cNoProgram;
}

/* ---- Is it all there? ---- */

static BOOL IsSameItem(const GROUPITEM *pi, const GROUPITEM *piOther)
{
    return lstrcmpW(pi->pszLabel, piOther->pszLabel) == 0 && GroupRec_IsSameCommand(pi->pszCommand, piOther->pszCommand) &&
        lstrcmpW(pi->pszIconFile, piOther->pszIconFile) == 0 && pi->iIcon == piOther->iIcon &&
        pi->fMinimized == piOther->fMinimized;
}

/* Every file of it, read with what reads those of others, and item by item beside what was meant. */
static BOOL CompareAll(const EXPORTPLAN *pPlan, EXPORTDONE *pDone)
{
    GROUPSOURCE source;
    WCHAR szFile[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind = INVALID_HANDLE_VALUE;
    UINT i, j, iPart, iFound, c = 0;
    BOOL fSame = TRUE;

    ZeroMemory(&source, sizeof(source));
    if (pPlan->nFormat == EXPORT_FOLDER)
        fSame = GroupFolder_AddGroups(&source, pDone->szFolder);
    else if (pPlan->nFormat == EXPORT_GRP)
        fSame = Path_Join(szFile, ARRAYSIZE(szFile), pDone->szFolder, L"PROGMAN.INI") && GroupSource_Add(&source, szFile);
    else if (Path_Join(szFile, ARRAYSIZE(szFile), pDone->szFolder, L"*.reg"))
    {
        hFind = FindFirstFileW(szFile, &fd);
        while (hFind != INVALID_HANDLE_VALUE && fSame)
        {
            fSame = Path_Join(szFile, ARRAYSIZE(szFile), pDone->szFolder, fd.cFileName) && GroupSource_Add(&source, szFile);
            if (!FindNextFileW(hFind, &fd))
                break;
        }
        if (hFind != INVALID_HANDLE_VALUE)
            FindClose(hFind);
    }
    GroupSource_Read(&source, c_formatGrp.uCodePage);
    for (iFound = 0; iFound < source.cFound; iFound++)
    {
        fSame = fSame && source.pFound[iFound].pg != NULL && source.pFound[iFound].pg->cBad == 0;
        c += source.pFound[iFound].pg != NULL ? source.pFound[iFound].pg->cItems : 0;
    }
    fSame = fSame && c == pPlan->cItems;

    /* With a file for each group they come in another order: then the number has to do. */
    if (fSame && pPlan->nFormat != EXPORT_FOLDER && (pPlan->nFormat == EXPORT_GRP || pPlan->fOneFile))
    {
        for (i = iFound = 0; fSame && i < pPlan->cGroups; i++)
        {
            const GROUPREC *pg = pPlan->pGroups[i].pg;
            UINT iItem = 0;

            for (iPart = 0; fSame && pg != NULL && iPart < pPlan->pGroups[i].cParts; iPart++, iFound++)
            {
                fSame = iFound < source.cFound;
                for (j = 0; fSame && j < source.pFound[iFound].pg->cItems; j++, iItem++)
                    fSame = iItem < pg->cItems && IsSameItem(&source.pFound[iFound].pg->pItems[j], &pg->pItems[iItem]);
            }
        }
    }
    pDone->cItems = c;
    GroupSource_Free(&source);
    return fSame;
}

void Export_Do(EXPORTPLAN *pPlan, EXPORTDONE *pDone)
{
    ZeroMemory(pDone, sizeof(*pDone));
    if (!MakeNewFolder(pPlan->szFolder, pDone->szFolder))
        return;
    pDone->cGroups = Export_CountTaken(pPlan);
    pDone->fDone = (pPlan->nFormat == EXPORT_FOLDER ? WriteFolders(pPlan, pDone) :
        pPlan->nFormat == EXPORT_REG ? WriteReg(pPlan, pDone) : WriteGrp(pPlan, pDone)) && CompareAll(pPlan, pDone);
}
