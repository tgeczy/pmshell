/*
 * GRPWRITE.C
 *   Writes groups for the old Program Managers.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "grpwrite.h"
#include "util.h"

#define TEXT_CCH        1024
#define LABEL_MOST_31   40      /* characters, in Windows 3.1 */
#define PATH_MOST_31    127

/* Where the icons stand, as Program Manager puts them itself. */
#define LEFT            21
#define STEP_X          75
#define STEP_Y          72
#define COLUMNS         5

/* Three planes of two bits are what no screen has. */
#define BITS_NONE       2
#define PLANES_NONE     3

typedef struct WRITER {
    const GRPFORMAT *pf;
    BYTE *pb;
    UINT  cb;
    UINT  cbRoom;
    BOOL  fFull;                /* it did not fit, or there was no memory */
} WRITER;

/* ---- Bytes ---- */

/* Room for so many at the end, all zero; returns where. */
static UINT Room(WRITER *pw, UINT cb)
{
    UINT at = pw->cb;

    if (pw->fFull || cb > pw->cbRoom - pw->cb)
    {
        pw->fFull = TRUE;
        return 0;
    }
    pw->cb += cb;
    return at;
}

static void PutWord(WRITER *pw, UINT at, UINT u)
{
    if (pw->fFull)
        return;
    pw->pb[at] = (BYTE)u;
    pw->pb[at + 1] = (BYTE)(u >> 8);
}

/* An offset, or another number that is twice as wide in Windows NT. */
static void PutWide(WRITER *pw, UINT at, UINT u)
{
    PutWord(pw, at, u);
    if (pw->pf->fWide)
        PutWord(pw, at + 2, u >> 16);
}

/* Each begins at an even place, and in Windows NT at one that four goes into. */
static void Align(WRITER *pw)
{
    UINT uStep = pw->pf->fWide ? 4 : 2;

    Room(pw, (uStep - pw->cb % uStep) % uStep);
}

static UINT PutText(WRITER *pw, const WCHAR *psz)
{
    char sz[2 * TEXT_CCH];
    UINT at, i, cch;

    if (pw->pf->fWide)
    {
        Align(pw);
        cch = (UINT)lstrlenW(psz) + 1;
        at = Room(pw, cch * 2);
        for (i = 0; !pw->fFull && i < cch; i++)
            PutWord(pw, at + 2 * i, psz[i]);
        return at;
    }

    cch = (UINT)WideCharToMultiByte(pw->pf->uCodePage, 0, psz, -1, sz, sizeof(sz), NULL, NULL);
    at = Room(pw, cch);
    if (cch == 0)
        pw->fFull = TRUE;
    if (!pw->fFull)
        CopyMemory(pw->pb + at, sz, cch);
    return at;
}

/* ---- What fits ---- */

BOOL GrpWrite_HasLetters(const WCHAR *psz, const GRPFORMAT *pf)
{
    char sz[2 * TEXT_CCH];
    BOOL fOther = FALSE;

    /* Without the flag one letter becomes another that looks like it, and nobody is told. */
    return pf->fWide || (WideCharToMultiByte(pf->uCodePage, WC_NO_BEST_FIT_CHARS, psz, -1, sz, sizeof(sz), NULL, &fOther) != 0 &&
        !fOther);
}

int GrpWrite_CheckItem(const GROUPITEM *pi, const GRPFORMAT *pf)
{
    UINT cchMost = pf->fWide ? TEXT_CCH / 2 : PATH_MOST_31;

    if (!GrpWrite_HasLetters(pi->pszLabel, pf) || !GrpWrite_HasLetters(pi->pszCommand, pf) ||
        !GrpWrite_HasLetters(pi->pszFolder, pf) || !GrpWrite_HasLetters(pi->pszIconFile, pf))
        return GRPITEM_LETTERS;
    return (UINT)lstrlenW(pi->pszLabel) > (UINT)(pf->fWide ? MAX_PATH - 1 : LABEL_MOST_31) ||
        (UINT)(lstrlenW(pi->pszCommand) + lstrlenW(pi->pszFolder) + 2) > cchMost ||
        (UINT)lstrlenW(pi->pszIconFile) > cchMost ? GRPITEM_LONG : GRPITEM_FITS;
}

/* ---- The items ---- */

/* The same for all: a white square in a frame, black and white. Returns where its bits are. */
static UINT PutPicture(WRITER *pw)
{
    UINT at, y;

    Align(pw);
    if (pw->pf->fWide)
    {
        /* A header, two colours, and then twice 32 lines from the bottom up: the picture, and what shows through. */
        at = Room(pw, 40 + 8 + 128 + 128);
        PutWide(pw, at, 40);
        PutWide(pw, at + 4, 32);
        PutWide(pw, at + 8, 64);
        PutWord(pw, at + 12, 1);
        PutWord(pw, at + 14, 1);
        PutWide(pw, at + 20, 256);
        PutWide(pw, at + 44, 0x00FFFFFF);
        y = at + 48;
    }
    else
    {
        /* Where the middle is, how large, and then what shows through before the picture. */
        at = Room(pw, 12 + 128 + 128);
        PutWord(pw, at, 16);
        PutWord(pw, at + 2, 16);
        PutWord(pw, at + 4, 32);
        PutWord(pw, at + 6, 32);
        PutWord(pw, at + 8, 4);
        PutWord(pw, at + 10, 0x0101);
        y = at + 12 + 128;
    }
    if (!pw->fFull)
    {
        UINT i;

        for (i = 4 * 2; i < 4 * 30; i++)
            pw->pb[y + i] = i % 4 == 0 ? 0x3F : i % 4 == 3 ? 0xFC : 0xFF;
    }
    return at;
}

/* "C:\WORK\EDIT.EXE A.TXT" and the folder of the program beside it: what GrpRead takes apart. TRUE if pszProgram is needed. */
static BOOL JoinCommand(const GROUPITEM *pi, WCHAR *pszOut, WCHAR *pszProgramFolder)
{
    WCHAR szProgram[TEXT_CCH];
    const WCHAR *pszRest = GroupRec_SplitCommand(pi->pszCommand, szProgram, ARRAYSIZE(szProgram));
    const WCHAR *pszFile = PathFindFileNameW(szProgram);
    BOOL fOther;

    Str_Copy(pszProgramFolder, TEXT_CCH, szProgram);
    *PathFindFileNameW(pszProgramFolder) = L'\0';
    Str_Copy(pszOut, TEXT_CCH, pi->pszFolder);
    if (pszOut[0] == L'\0' || pszProgramFolder[0] == L'\0')
    {
        Str_Copy(pszOut, TEXT_CCH, pi->pszCommand);
        return FALSE;
    }
    if (pszOut[lstrlenW(pszOut) - 1] != L'\\')
        Str_Cat(pszOut, TEXT_CCH, L"\\");

    /* A program with a space in its path has all of it in quotes, behind the folder. */
    if (StrChrW(szProgram, L' ') != NULL)
    {
        Str_Cat(pszOut, TEXT_CCH, L"\"");
        Str_Cat(pszOut, TEXT_CCH, szProgram);
        Str_Cat(pszOut, TEXT_CCH, L"\"");
        Str_Cat(pszOut, TEXT_CCH, pszRest);
        return FALSE;
    }

    /* Also if only the case differs: it is to come back as it was. */
    fOther = StrCmpW(pszOut, pszProgramFolder) != 0;
    Str_Cat(pszOut, TEXT_CCH, pszFile);
    Str_Cat(pszOut, TEXT_CCH, pszRest);
    return fOther;
}

static void PutItem(WRITER *pw, const GROUPITEM *pi, UINT iSlot, UINT atSlots, WCHAR *pszCommand, WCHAR *pszFolder)
{
    BOOL fWide = pw->pf->fWide;
    UINT at, atPicture;

    JoinCommand(pi, pszCommand, pszFolder);
    Align(pw);
    at = Room(pw, fWide ? 32 : 24);
    PutWide(pw, atSlots + iSlot * (fWide ? 4 : 2), at);
    PutWide(pw, at, LEFT + STEP_X * (iSlot % COLUMNS));
    PutWide(pw, at + (fWide ? 4 : 2), STEP_Y * (iSlot / COLUMNS));
    if (fWide)
    {
        PutWord(pw, at + 8, 1);
        PutWord(pw, at + 10, 3);
        PutWord(pw, at + 12, 40 + 8 + 128 + 128);
        PutWord(pw, at + 14, (UINT)pi->iIcon);
        PutWide(pw, at + 20, PutText(pw, pi->pszLabel));
        PutWide(pw, at + 24, PutText(pw, pszCommand));
        PutWide(pw, at + 28, PutText(pw, pi->pszIconFile));
        PutWide(pw, at + 16, PutPicture(pw));
        return;
    }
    PutWord(pw, at + 4, (UINT)pi->iIcon);
    PutWord(pw, at + 6, 12);
    PutWord(pw, at + 8, 128);
    PutWord(pw, at + 10, 128);
    PutWord(pw, at + 18, PutText(pw, pi->pszLabel));
    PutWord(pw, at + 20, PutText(pw, pszCommand));
    PutWord(pw, at + 22, PutText(pw, pi->pszIconFile));
    atPicture = PutPicture(pw);
    PutWord(pw, at + 12, atPicture);
    PutWord(pw, at + 14, atPicture + 12);
    PutWord(pw, at + 16, atPicture + 12 + 128);
}

/* ---- The tags behind the group ---- */

static void PutTag(WRITER *pw, UINT uTag, UINT iSlot, const WCHAR *psz, UINT u, UINT cbData)
{
    UINT cbHead = pw->pf->fWide ? 12 : 6, at = Room(pw, cbHead);

    if (psz != NULL)
        PutText(pw, psz);
    else if (cbData > 0)
    {
        UINT atData = Room(pw, cbData);

        PutWord(pw, atData, u);
        if (cbData > 2)
            PutWord(pw, atData + 2, u >> 16);
    }
    Align(pw);
    PutWord(pw, at, uTag);
    PutWide(pw, at + (pw->pf->fWide ? 4 : 2), iSlot);
    PutWord(pw, at + (pw->pf->fWide ? 8 : 4), uTag == 0xFFFF ? 0 : pw->cb - at);
}

static void PutTags(WRITER *pw, const GROUPREC *pg, UINT iFirst, UINT c, WCHAR *pszCommand, WCHAR *pszFolder)
{
    UINT i;

    PutTag(pw, 0x8000, 0xFFFF, NULL, 'P' | 'M' << 8 | 'C' << 16 | (UINT)'C' << 24, 4);
    for (i = 0; i < c; i++)
    {
        const GROUPITEM *pi = &pg->pItems[iFirst + i];

        if (JoinCommand(pi, pszCommand, pszFolder))
            PutTag(pw, 0x8101, i, pszFolder, 0, 0);
        if (pi->wKey != 0)
            PutTag(pw, 0x8102, i, NULL, pi->wKey, 2);
        if (pi->fMinimized)
            PutTag(pw, 0x8103, i, NULL, 0, 0);
    }
    PutTag(pw, 0xFFFF, 0xFFFF, NULL, 0, 0);
}

/* ---- All of it ---- */

/* With c items, or with fewer bytes than it takes if that is too many. */
static BOOL Write(WRITER *pw, const GROUPREC *pg, const WCHAR *pszTitle, UINT iFirst, UINT c, WCHAR *pszCommand,
    WCHAR *pszFolder)
{
    BOOL fWide = pw->pf->fWide;
    UINT cSlots = fWide ? (c + 15) / 16 * 16 : c;       /* Windows NT has them in sixteens */
    UINT atSlots = fWide ? 56 : 34, i, u = 0;

    pw->cb = 0;
    pw->fFull = FALSE;
    ZeroMemory(pw->pb, pw->cbRoom);
    Room(pw, atSlots + cSlots * (fWide ? 4 : 2));
    if (pw->fFull)
        return FALSE;
    CopyMemory(pw->pb, fWide ? "PMUC" : "PMCC", 4);
    PutWide(pw, fWide ? 36 : 22, PutText(pw, pszTitle));
    if (fWide)
    {
        PutWord(pw, 40, 32);
        PutWord(pw, 42, 32);
        PutWord(pw, 44, BITS_NONE | PLANES_NONE << 8);
        PutWord(pw, 48, cSlots);
    }
    else
    {
        PutWord(pw, 8, SW_SHOWNORMAL);
        PutWord(pw, 10, 20);
        PutWord(pw, 12, 20);
        PutWord(pw, 14, 420);
        PutWord(pw, 16, 240);
        PutWord(pw, 24, 32);
        PutWord(pw, 26, 32);
        PutWord(pw, 28, BITS_NONE | PLANES_NONE << 8);
        PutWord(pw, 32, cSlots);
    }
    for (i = 0; !pw->fFull && i < c; i++)
        PutItem(pw, &pg->pItems[iFirst + i], i, atSlots, pszCommand, pszFolder);
    Align(pw);
    PutWide(pw, fWide ? 4 : 6, pw->cb);
    PutTags(pw, pg, iFirst, c, pszCommand, pszFolder);
    if (pw->fFull)
        return FALSE;

    /* All words of a file of Windows 3.1 are 0 together. */
    for (i = 0; !fWide && i + 2 <= pw->cb; i += 2)
        u += pw->pb[i] | (UINT)pw->pb[i + 1] << 8;
    if (!fWide)
        PutWord(pw, 4, 0u - u);
    return TRUE;
}

BYTE *GrpWrite(const GROUPREC *pg, const WCHAR *pszTitle, UINT iFirst, const GRPFORMAT *pf, UINT *pcb, UINT *pcTaken)
{
    WCHAR *pszTexts = Mem_Alloc(2 * TEXT_CCH * sizeof(WCHAR));
    UINT c = pg->cItems - iFirst;
    BOOL fDone = FALSE;
    WRITER w;

    ZeroMemory(&w, sizeof(w));
    w.pf = pf;
    w.cbRoom = pf->cbMost & ~3u;
    w.pb = Mem_Alloc(w.cbRoom);
    if (c > GRP_ITEMS_MOST)
        c = GRP_ITEMS_MOST;

    /* One fewer, until it fits. */
    while (w.pb != NULL && pszTexts != NULL)
    {
        fDone = Write(&w, pg, pszTitle, iFirst, c, pszTexts, pszTexts + TEXT_CCH);
        if (fDone || c == 0)
            break;
        c--;
    }
    Mem_Free(pszTexts);
    if (!fDone)
    {
        Mem_Free(w.pb);
        w.pb = NULL;
    }
    *pcb = fDone ? w.cb : 0;
    *pcTaken = fDone ? c : 0;
    return w.pb;
}
