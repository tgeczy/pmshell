/*
 * NOCRT.C
 *   The two routines a C compiler calls on its own, for filling and
 *   copying memory. PMShell is built without the C runtime library, so
 *   that the program is one small file that needs nothing installed;
 *   these two are all it has to bring along.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include <stddef.h>

void *memset(void *pvDest, int nValue, size_t cb);
void *memcpy(void *pvDest, const void *pvSrc, size_t cb);
void *memmove(void *pvDest, const void *pvSrc, size_t cb);
int memcmp(const void *pv1, const void *pv2, size_t cb);

/* Microsoft's compiler asks for this name wherever a number has a decimal point. */
#if defined(_MSC_VER)
int _fltused = 0;
#endif

/*
 * A compiler that sees a loop filling memory may turn it into a call to
 * memset, which here would be a call to itself. So these are compiled
 * as written.
 */
#if defined(_MSC_VER)
#pragma optimize("", off)
#pragma function(memset, memcpy, memcmp)
#define PLAIN_LOOPS
#elif defined(__GNUC__)
#define PLAIN_LOOPS __attribute__((optimize("no-tree-loop-distribute-patterns")))
#else
#define PLAIN_LOOPS
#endif

PLAIN_LOOPS void *memset(void *pvDest, int nValue, size_t cb)
{
    unsigned char *pb = pvDest;

    while (cb--)
        *pb++ = (unsigned char)nValue;

    return pvDest;
}

PLAIN_LOOPS void *memcpy(void *pvDest, const void *pvSrc, size_t cb)
{
    unsigned char *pbDest = pvDest;
    const unsigned char *pbSrc = pvSrc;

    while (cb--)
        *pbDest++ = *pbSrc++;

    return pvDest;
}

PLAIN_LOOPS void *memmove(void *pvDest, const void *pvSrc, size_t cb)
{
    unsigned char *pbDest = pvDest;
    const unsigned char *pbSrc = pvSrc;

    if (pbDest <= pbSrc)
        return memcpy(pvDest, pvSrc, cb);

    while (cb--)
        pbDest[cb] = pbSrc[cb];

    return pvDest;
}

PLAIN_LOOPS int memcmp(const void *pv1, const void *pv2, size_t cb)
{
    const unsigned char *pb1 = pv1;
    const unsigned char *pb2 = pv2;

    for (; cb > 0; cb--, pb1++, pb2++)
    {
        if (*pb1 != *pb2)
            return *pb1 < *pb2 ? -1 : 1;
    }

    return 0;
}
