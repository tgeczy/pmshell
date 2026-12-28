/*
 * UNZIP.C
 *   Takes the files out of a zip, written after RFC 1951 and the
 *   description of the format by PKWARE. Every length comes from the file
 *   and is checked before it is used.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "unzip.h"
#include "util.h"

#define CB_END          22          /* the record at the end of a zip */
#define CB_CENTRAL      46
#define CB_LOCAL        30
#define CB_FILE_MAX     0x02000000  /* nothing of ours is near 32 MB */

#define METHOD_STORED   0
#define METHOD_DEFLATED 8

#define BITS_MAX        15          /* the longest code */
#define LITERALS        288
#define DISTANCES       30
#define END_OF_BLOCK    256

static WORD Word(const BYTE *pb)
{
    return (WORD)(pb[0] | pb[1] << 8);
}

static DWORD Dword(const BYTE *pb)
{
    return Word(pb) | (DWORD)Word(pb + 2) << 16;
}

/* ---- What is in the zip ---- */

static const BYTE *FindEnd(const BYTE *pbZip, DWORD cbZip)
{
    DWORD ib;

    if (cbZip < CB_END)
        return NULL;

    /* A comment may follow it. */
    for (ib = cbZip - CB_END; ; ib--)
    {
        if (Dword(pbZip + ib) == 0x06054b50)
            return pbZip + ib;
        if (ib == 0 || cbZip - ib > CB_END + 0xFFFF)
            return NULL;
    }
}

UINT Unzip_Count(const BYTE *pbZip, DWORD cbZip)
{
    const BYTE *pbEnd = FindEnd(pbZip, cbZip);

    return pbEnd != NULL ? Word(pbEnd + 10) : 0;
}

BOOL Unzip_GetEntry(const BYTE *pbZip, DWORD cbZip, UINT iEntry, ZIPENTRY *pze)
{
    const BYTE *pbEnd = FindEnd(pbZip, cbZip);
    const BYTE *pb;
    DWORD ib;
    UINT i;
    int cchName;

    if (pbEnd == NULL || iEntry >= Word(pbEnd + 10))
        return FALSE;

    ib = Dword(pbEnd + 16);
    for (i = 0; ; i++)
    {
        if (ib > cbZip || cbZip - ib < CB_CENTRAL || Dword(pbZip + ib) != 0x02014b50)
            return FALSE;

        pb = pbZip + ib;
        if (cbZip - ib - CB_CENTRAL < Word(pb + 28))
            return FALSE;
        if (i == iEntry)
            break;
        ib += CB_CENTRAL + (DWORD)Word(pb + 28) + Word(pb + 30) + Word(pb + 32);
    }

    ZeroMemory(pze, sizeof(*pze));
    pze->wMethod = Word(pb + 10);
    pze->dwCrc = Dword(pb + 16);
    pze->cbPacked = Dword(pb + 20);
    pze->cb = Dword(pb + 24);
    pze->ibLocal = Dword(pb + 42);

    cchName = MultiByteToWideChar(CP_UTF8, 0, (const char *)pb + CB_CENTRAL, Word(pb + 28),
        pze->szName, ARRAYSIZE(pze->szName) - 1);
    pze->szName[cchName] = L'\0';
    return cchName > 0;
}

/* ---- Deflate ---- */

typedef struct INFLATE {
    const BYTE *pbIn;
    const BYTE *pbInEnd;
    DWORD dwBits;           /* read, but not used yet; the lowest one comes first */
    int   cBits;
    BYTE *pbOut;
    DWORD ibOut;
    DWORD cbOut;
    BOOL  fBad;             /* it is cut short, or no deflate */
} INFLATE;

/* How many codes there are of each length, and the symbols in the order of their codes. */
typedef struct CODES {
    WORD awCount[BITS_MAX + 1];
    WORD awSymbol[LITERALS];
} CODES;

static DWORD GetBits(INFLATE *pi, int cBits)
{
    DWORD dw;

    while (pi->cBits < cBits)
    {
        if (pi->pbIn >= pi->pbInEnd)
        {
            pi->fBad = TRUE;
            return 0;
        }
        pi->dwBits |= (DWORD)*pi->pbIn++ << pi->cBits;
        pi->cBits += 8;
    }

    dw = pi->dwBits & ((1u << cBits) - 1);
    pi->dwBits >>= cBits;
    pi->cBits -= cBits;
    return dw;
}

/* FALSE if the lengths do not make a code. One that leaves some out is good only with a single symbol. */
static BOOL MakeCodes(CODES *pc, const BYTE *pbLengths, UINT cSymbols)
{
    WORD awFirst[BITS_MAX + 2];
    int nLeft = 1;
    UINT i;

    ZeroMemory(pc, sizeof(*pc));
    for (i = 0; i < cSymbols; i++)
        pc->awCount[pbLengths[i]]++;
    pc->awCount[0] = 0;

    awFirst[1] = 0;
    for (i = 1; i <= BITS_MAX; i++)
    {
        nLeft = 2 * nLeft - pc->awCount[i];
        if (nLeft < 0)
            return FALSE;
        awFirst[i + 1] = (WORD)(awFirst[i] + pc->awCount[i]);
    }

    for (i = 0; i < cSymbols; i++)
    {
        if (pbLengths[i] != 0)
            pc->awSymbol[awFirst[pbLengths[i]]++] = (WORD)i;
    }
    return nLeft == 0 || awFirst[BITS_MAX + 1] <= 1;
}

static UINT GetSymbol(INFLATE *pi, const CODES *pc)
{
    int nCode = 0, nFirst = 0, iSymbol = 0;
    int i;

    for (i = 1; i <= BITS_MAX && !pi->fBad; i++)
    {
        nCode |= (int)GetBits(pi, 1);
        if (nCode - nFirst < pc->awCount[i])
            return pc->awSymbol[iSymbol + nCode - nFirst];

        iSymbol += pc->awCount[i];
        nFirst = (nFirst + pc->awCount[i]) << 1;
        nCode <<= 1;
    }

    pi->fBad = TRUE;
    return END_OF_BLOCK;
}

static void PutByte(INFLATE *pi, BYTE b)
{
    if (pi->ibOut < pi->cbOut)
        pi->pbOut[pi->ibOut++] = b;
    else
        pi->fBad = TRUE;
}

static void ReadPacked(INFLATE *pi, const CODES *pcLiterals, const CODES *pcDistances)
{
    static const WORD c_awLength[] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const BYTE c_abLengthBits[] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const WORD c_awDistance[] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769,
        1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
    };
    UINT uSymbol;

    while (!pi->fBad && (uSymbol = GetSymbol(pi, pcLiterals)) != END_OF_BLOCK)
    {
        DWORD cb, cbBack;

        if (uSymbol < END_OF_BLOCK)
        {
            PutByte(pi, (BYTE)uSymbol);
            continue;
        }

        uSymbol -= END_OF_BLOCK + 1;
        if (uSymbol >= ARRAYSIZE(c_awLength))
        {
            pi->fBad = TRUE;
            return;
        }
        cb = c_awLength[uSymbol] + GetBits(pi, c_abLengthBits[uSymbol]);

        uSymbol = GetSymbol(pi, pcDistances);
        if (pi->fBad || uSymbol >= ARRAYSIZE(c_awDistance))
        {
            pi->fBad = TRUE;
            return;
        }
        cbBack = c_awDistance[uSymbol] + GetBits(pi, uSymbol < 2 ? 0 : (int)(uSymbol / 2 - 1));
        if (cbBack > pi->ibOut)
        {
            pi->fBad = TRUE;
            return;
        }
        for (; cb > 0 && !pi->fBad; cb--)
            PutByte(pi, pi->pbOut[pi->ibOut - cbBack]);
    }
}

static void ReadStored(INFLATE *pi)
{
    DWORD cb;

    /* It begins on a whole byte, and there are never eight bits or more waiting here. */
    pi->dwBits = 0;
    pi->cBits = 0;
    if (pi->pbInEnd - pi->pbIn < 4 || Word(pi->pbIn) != (WORD)~Word(pi->pbIn + 2))
    {
        pi->fBad = TRUE;
        return;
    }

    cb = Word(pi->pbIn);
    pi->pbIn += 4;
    if ((DWORD)(pi->pbInEnd - pi->pbIn) < cb || pi->cbOut - pi->ibOut < cb)
    {
        pi->fBad = TRUE;
        return;
    }
    CopyMemory(pi->pbOut + pi->ibOut, pi->pbIn, cb);
    pi->pbIn += cb;
    pi->ibOut += cb;
}

static void ReadFixed(INFLATE *pi)
{
    BYTE abLengths[LITERALS];
    CODES cLiterals, cDistances;
    UINT i;

    for (i = 0; i < LITERALS; i++)
        abLengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    MakeCodes(&cLiterals, abLengths, LITERALS);

    /* Two of the 32 codes of five bits stand for nothing, so this one is not whole. */
    for (i = 0; i < DISTANCES; i++)
        abLengths[i] = 5;
    MakeCodes(&cDistances, abLengths, DISTANCES);
    ReadPacked(pi, &cLiterals, &cDistances);
}

static void ReadDynamic(INFLATE *pi)
{
    static const BYTE c_abOrder[] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    BYTE abLengths[LITERALS + DISTANCES + 2];
    CODES cLiterals, cDistances;
    UINT cLiteral = GetBits(pi, 5) + 257;
    UINT cDistance = GetBits(pi, 5) + 1;
    UINT cLengths = GetBits(pi, 4) + 4;
    UINT i;

    ZeroMemory(abLengths, sizeof(abLengths));
    for (i = 0; i < cLengths; i++)
        abLengths[c_abOrder[i]] = (BYTE)GetBits(pi, 3);
    if (pi->fBad || cLiteral > 286 || cDistance > DISTANCES || !MakeCodes(&cLiterals, abLengths, ARRAYSIZE(c_abOrder)))
    {
        pi->fBad = TRUE;
        return;
    }

    for (i = 0; i < cLiteral + cDistance && !pi->fBad; )
    {
        UINT uSymbol = GetSymbol(pi, &cLiterals);
        BYTE bLength = 0;
        UINT cTimes;

        if (uSymbol < 16)
        {
            abLengths[i++] = (BYTE)uSymbol;
            continue;
        }

        if (uSymbol == 16)
        {
            if (i == 0)
            {
                pi->fBad = TRUE;
                return;
            }
            bLength = abLengths[i - 1];
            cTimes = 3 + GetBits(pi, 2);
        }
        else
            cTimes = uSymbol == 17 ? 3 + GetBits(pi, 3) : 11 + GetBits(pi, 7);

        if (i + cTimes > cLiteral + cDistance)
        {
            pi->fBad = TRUE;
            return;
        }
        while (cTimes-- > 0)
            abLengths[i++] = bLength;
    }

    if (pi->fBad || abLengths[END_OF_BLOCK] == 0 || !MakeCodes(&cLiterals, abLengths, cLiteral) ||
        !MakeCodes(&cDistances, abLengths + cLiteral, cDistance))
    {
        pi->fBad = TRUE;
        return;
    }
    ReadPacked(pi, &cLiterals, &cDistances);
}

static BOOL Inflate(const BYTE *pbIn, DWORD cbIn, BYTE *pbOut, DWORD cbOut)
{
    INFLATE inf;
    BOOL fLast;

    ZeroMemory(&inf, sizeof(inf));
    inf.pbIn = pbIn;
    inf.pbInEnd = pbIn + cbIn;
    inf.pbOut = pbOut;
    inf.cbOut = cbOut;

    do
    {
        fLast = (BOOL)GetBits(&inf, 1);
        switch (GetBits(&inf, 2))
        {
        case 0:  ReadStored(&inf);  break;
        case 1:  ReadFixed(&inf);   break;
        case 2:  ReadDynamic(&inf); break;
        default: inf.fBad = TRUE;   break;
        }
    } while (!fLast && !inf.fBad);

    return !inf.fBad && inf.ibOut == cbOut;
}

/* ---- One file ---- */

static DWORD GetCrc(const BYTE *pb, DWORD cb)
{
    DWORD dwCrc = MAXDWORD;
    int i;

    while (cb-- > 0)
    {
        dwCrc ^= *pb++;
        for (i = 0; i < 8; i++)
            dwCrc = dwCrc >> 1 ^ (dwCrc & 1 ? 0xEDB88320 : 0);
    }
    return ~dwCrc;
}

BYTE *Unzip_GetFile(const BYTE *pbZip, DWORD cbZip, const ZIPENTRY *pze)
{
    const BYTE *pb;
    BYTE *pbFile;
    DWORD ib = pze->ibLocal;
    BOOL fDone = FALSE;

    if (ib > cbZip || cbZip - ib < CB_LOCAL || Dword(pbZip + ib) != 0x04034b50 || pze->cb > CB_FILE_MAX)
        return NULL;

    pb = pbZip + ib;
    ib += CB_LOCAL + (DWORD)Word(pb + 26) + Word(pb + 28);
    if (ib > cbZip || cbZip - ib < pze->cbPacked)
        return NULL;

    pbFile = Mem_Alloc(pze->cb + 1);
    if (pbFile == NULL)
        return NULL;

    if (pze->wMethod == METHOD_STORED && pze->cb == pze->cbPacked)
    {
        CopyMemory(pbFile, pbZip + ib, pze->cb);
        fDone = TRUE;
    }
    else if (pze->wMethod == METHOD_DEFLATED)
        fDone = Inflate(pbZip + ib, pze->cbPacked, pbFile, pze->cb);

    if (fDone && GetCrc(pbFile, pze->cb) == pze->dwCrc)
        return pbFile;

    Mem_Free(pbFile);
    return NULL;
}
