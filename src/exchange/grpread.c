/*
 * GRPREAD.C
 *   Reads the groups of the old Program Managers.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "grpread.h"
#include "util.h"

#define TEXT_CCH        1024    /* the longest path or command that is believed */

/* Where things are, from the beginning of the file, of an item, and of a tag. */
typedef struct LAYOUT {
    BOOL fWide;                 /* offsets have 32 bits, and the text is Unicode */
    UINT atSize, atTitle, atCount, atItems;
    UINT cbItem, atX, atY, atIcon, atLabel, atCommand, atIconFile;
    UINT cbTag, atTagItem, atTagSize;
} LAYOUT;

static const LAYOUT c_lOld  = { FALSE, 6, 22, 32, 34, 24, 0, 2, 4, 18, 20, 22, 6, 2, 4 };
static const LAYOUT c_lWide = { TRUE, 4, 36, 48, 56, 32, 0, 4, 14, 20, 24, 28, 12, 4, 8 };

#define TAG_MAGIC       0x8000
#define TAG_FOLDER      0x8101  /* where the program is */
#define TAG_KEY         0x8102
#define TAG_MINIMIZED   0x8103
#define TAG_LAST        0xFFFF
#define ITEMS_MAX       1000

/* Too much for the stack. */
typedef struct TEXTS {
    WCHAR szLabel[TEXT_CCH], szCommand[TEXT_CCH], szIconFile[TEXT_CCH];
    WCHAR szFolder[TEXT_CCH];       /* the one of the tag, where the program is */
    WCHAR szProgram[TEXT_CCH], szNew[2 * TEXT_CCH + 4];
} TEXTS;

typedef struct READER {
    const BYTE *pb;
    UINT cb;                    /* all of it */
    UINT cbGroup;               /* without the tags */
    UINT uCodePage;
    const LAYOUT *pl;
    TEXTS *pt;
} READER;

/* ---- Bytes ---- */

static BOOL IsInside(const READER *pr, UINT at, UINT cb)
{
    return at <= pr->cb && cb <= pr->cb - at;
}

/* These two are for places that have been found to be inside. */
static UINT Word(const READER *pr, UINT at)
{
    return pr->pb[at] | (UINT)pr->pb[at + 1] << 8;
}

static UINT Dword(const READER *pr, UINT at)
{
    return Word(pr, at) | Word(pr, at + 2) << 16;
}

static UINT Offset(const READER *pr, UINT at)
{
    return pr->pl->fWide ? Dword(pr, at) : Word(pr, at);
}

/* The text at this place, which has to end before atEnd. */
static BOOL Text(const READER *pr, UINT at, UINT atEnd, WCHAR *pszOut)
{
    UINT i, cch = 0;

    if (atEnd > pr->cb || at >= atEnd)
        return FALSE;

    if (pr->pl->fWide)
    {
        for (i = at; cch < TEXT_CCH; i += 2, cch++)
        {
            if (atEnd - i < 2)
                return FALSE;
            pszOut[cch] = (WCHAR)Word(pr, i);
            if (pszOut[cch] == L'\0')
                return TRUE;
        }
        return FALSE;
    }

    while (at + cch < atEnd && pr->pb[at + cch] != 0)
        cch++;
    if (at + cch == atEnd || cch >= TEXT_CCH)
        return FALSE;
    if (cch == 0)
    {
        pszOut[0] = L'\0';
        return TRUE;
    }

    i = (UINT)MultiByteToWideChar(pr->uCodePage, 0, (const char *)pr->pb + at, (int)cch, pszOut, TEXT_CCH - 1);
    pszOut[i] = L'\0';
    return i != 0;
}

/* ---- What it is ---- */

static BOOL Begins(const BYTE *pb, UINT cb, const char *psz)
{
    return cb >= 4 && pb[0] == psz[0] && pb[1] == psz[1] && pb[2] == psz[2] && pb[3] == psz[3];
}

BOOL GrpRead_IsUnicode(const BYTE *pb, UINT cb)
{
    return Begins(pb, cb, "PMUC");
}

/* All the words of a file of Windows 3.1 together are 0. */
static BOOL IsWhole(const READER *pr)
{
    UINT uSum = 0, at;

    for (at = 0; at + 2 <= pr->cb; at += 2)
        uSum += Word(pr, at);
    return (uSum & 0xFFFF) == 0;
}

/* ---- Items ---- */

/* "C:\WORK\EDIT.EXE A.TXT" with the program in C:\DOS\: that is C:\DOS\EDIT.EXE A.TXT, and it starts in C:\WORK. */
static BOOL SetCommand(TEXTS *pt, GROUPITEM *pi)
{
    const WCHAR *pszRest;
    WCHAR *pszQuote = StrChrW(pt->szCommand, L'"');

    /* C:\WORK\"C:\Program Files\EDIT.EXE" A.TXT: a program in quotes has its own path, and only the folder is before it. */
    if (pszQuote != NULL && pszQuote > pt->szCommand && pszQuote[-1] == L'\\' &&
        (pszQuote[1] == L'\\' || (pszQuote[1] != L'\0' && pszQuote[2] == L':')))
    {
        if (!GroupRec_Set(&pi->pszCommand, pszQuote))
            return FALSE;
        *pszQuote = L'\0';
        PathRemoveBackslashW(pt->szCommand);
        return GroupRec_Set(&pi->pszFolder, pt->szCommand);
    }

    if (pt->szFolder[0] == L'\0')
        return GroupRec_Set(&pi->pszCommand, pt->szCommand);

    pszRest = GroupRec_SplitCommand(pt->szCommand, pt->szProgram, TEXT_CCH);
    Str_Copy(pt->szNew, ARRAYSIZE(pt->szNew), pt->szFolder);
    if (pt->szFolder[lstrlenW(pt->szFolder) - 1] != L'\\')
        Str_Cat(pt->szNew, ARRAYSIZE(pt->szNew), L"\\");
    Str_Cat(pt->szNew, ARRAYSIZE(pt->szNew), PathFindFileNameW(pt->szProgram));

    *PathFindFileNameW(pt->szProgram) = L'\0';
    PathRemoveBackslashW(pt->szProgram);
    return GroupRec_SetCommand(pi, pt->szNew, pszRest) && GroupRec_Set(&pi->pszFolder, pt->szProgram);
}

/*
 * A shortcut key as Windows 3.1 takes one: with two of Ctrl, Alt and Shift.
 * Any other would be taken away from all programs, such as the letter A.
 */
static WORD CheckedKey(UINT u)
{
    UINT uWith = HIBYTE(u) & (HOTKEYF_SHIFT | HOTKEYF_CONTROL | HOTKEYF_ALT);

    return LOBYTE(u) != 0 && (uWith & (uWith - 1)) != 0 ? (WORD)u : 0;
}

#define TAGS_MOST   4000

/* The tags are behind the group, each with its length. FALSE if they do not hold together. */
static BOOL ReadTags(const READER *pr, UINT iSlot, WCHAR *pszFolder, GROUPITEM *pi)
{
    const LAYOUT *pl = pr->pl;
    UINT at = pr->cbGroup, cTags = 0;

    pszFolder[0] = L'\0';
    while (at < pr->cb)
    {
        UINT uTag, cbTag, iItem;

        /* Three for an item are all there can be. */
        if (++cTags > TAGS_MOST)
            return FALSE;

        /* In the registry some bytes may be left over. */
        if (!IsInside(pr, at, pl->cbTag))
            return at == pr->cbGroup;
        uTag = Word(pr, at);
        if (uTag == TAG_LAST)
            return TRUE;
        if (at == pr->cbGroup && uTag != TAG_MAGIC)
            return TRUE;                /* something else, which is not for us */

        iItem = Word(pr, at + pl->atTagItem);
        cbTag = Word(pr, at + pl->atTagSize);
        if (cbTag < pl->cbTag || !IsInside(pr, at, cbTag))
            return FALSE;

        if (iItem == iSlot)
        {
            if (uTag == TAG_FOLDER && !Text(pr, at + pl->cbTag, at + cbTag, pszFolder))
                return FALSE;
            if (uTag == TAG_KEY && cbTag >= pl->cbTag + 2)
                pi->wKey = CheckedKey(Word(pr, at + pl->cbTag));
            if (uTag == TAG_MINIMIZED)
                pi->fMinimized = TRUE;
        }
        at += cbTag;
    }
    return TRUE;
}

/* GRP_READ, or why not. */
static int ReadItem(const READER *pr, UINT iSlot, UINT at, GROUPREC *pg)
{
    const LAYOUT *pl = pr->pl;
    TEXTS *pt = pr->pt;
    GROUPITEM tags, *pi;

    ZeroMemory(&tags, sizeof(tags));
    if (!IsInside(pr, at, pl->cbItem) ||
        !Text(pr, Offset(pr, at + pl->atLabel), pr->cbGroup, pt->szLabel) ||
        !Text(pr, Offset(pr, at + pl->atCommand), pr->cbGroup, pt->szCommand) ||
        !Text(pr, Offset(pr, at + pl->atIconFile), pr->cbGroup, pt->szIconFile) ||
        !ReadTags(pr, iSlot, pt->szFolder, &tags))
        return GRP_DAMAGED;

    pi = GroupRec_Add(pg);
    if (pi == NULL || !GroupRec_Set(&pi->pszLabel, pt->szLabel) || !GroupRec_Set(&pi->pszIconFile, pt->szIconFile) ||
        !SetCommand(pt, pi))
        return GRP_NOMEMORY;

    pi->x = pl->fWide ? (int)Dword(pr, at + pl->atX) : (short)Word(pr, at + pl->atX);
    pi->y = pl->fWide ? (int)Dword(pr, at + pl->atY) : (short)Word(pr, at + pl->atY);
    pi->iIcon = (int)Word(pr, at + pl->atIcon);
    pi->wKey = tags.wKey;
    pi->fMinimized = tags.fMinimized;
    return GRP_READ;
}

static int Read(const BYTE *pb, UINT cb, UINT uCodePage, TEXTS *pt, GROUPREC **ppg)
{
    READER r;
    GROUPREC *pg;
    UINT c, i;
    int nResult = GRP_READ;

    r.pb = pb;
    r.pt = pt;
    r.cb = cb;
    r.uCodePage = uCodePage;
    r.pl = GrpRead_IsUnicode(pb, cb) ? &c_lWide : &c_lOld;
    if (!r.pl->fWide && !Begins(pb, cb, "PMCC"))
        return GRP_NOTONE;

    if (!IsInside(&r, 0, r.pl->atItems) || (!r.pl->fWide && !IsWhole(&r)))
        return GRP_DAMAGED;
    r.cbGroup = Offset(&r, r.pl->atSize);
    c = Word(&r, r.pl->atCount);
    if (r.cbGroup > cb || c > ITEMS_MAX || !IsInside(&r, r.pl->atItems, c * (r.pl->fWide ? 4 : 2)) ||
        !Text(&r, Offset(&r, r.pl->atTitle), r.cbGroup, pt->szLabel))
        return GRP_DAMAGED;

    pg = GroupRec_New();
    if (pg == NULL)
        return GRP_NOMEMORY;
    if (!GroupRec_Set(&pg->pszTitle, pt->szLabel))
        nResult = GRP_NOMEMORY;

    /* A slot with 0 is one of an item that was deleted. The tags count it all the same. */
    for (i = 0; i < c && nResult != GRP_NOMEMORY; i++)
    {
        UINT at = Offset(&r, r.pl->atItems + i * (r.pl->fWide ? 4 : 2));

        if (at == 0)
            continue;
        nResult = ReadItem(&r, i, at, pg);
        if (nResult == GRP_DAMAGED)
            pg->cBad++;
    }

    if (nResult == GRP_NOMEMORY)
    {
        GroupRec_Free(pg);
        return GRP_NOMEMORY;
    }
    *ppg = pg;
    return GRP_READ;
}

int GrpRead(const BYTE *pb, UINT cb, UINT uCodePage, GROUPREC **ppg)
{
    TEXTS *pt = Mem_Alloc(sizeof(*pt));
    int nResult = GRP_NOMEMORY;

    *ppg = NULL;
    if (pt != NULL)
        nResult = Read(pb, cb, uCodePage, pt, ppg);
    Mem_Free(pt);
    return nResult;
}
