/*
 * SHA256.C
 *   SHA-256, written after FIPS 180-4.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "sha256.h"

#define CB_BLOCK    64

static const DWORD c_adwRound[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

static DWORD Turn(DWORD dw, int cBits)
{
    return dw >> cBits | dw << (32 - cBits);
}

static void AddBlock(DWORD *adwHash, const BYTE *pb)
{
    DWORD adw[64];
    DWORD a = adwHash[0], b = adwHash[1], c = adwHash[2], d = adwHash[3];
    DWORD e = adwHash[4], f = adwHash[5], g = adwHash[6], h = adwHash[7];
    int i;

    for (i = 0; i < 16; i++)
        adw[i] = (DWORD)pb[4 * i] << 24 | (DWORD)pb[4 * i + 1] << 16 | (DWORD)pb[4 * i + 2] << 8 | pb[4 * i + 3];
    for (; i < 64; i++)
        adw[i] = adw[i - 16] + (Turn(adw[i - 15], 7) ^ Turn(adw[i - 15], 18) ^ adw[i - 15] >> 3) +
            adw[i - 7] + (Turn(adw[i - 2], 17) ^ Turn(adw[i - 2], 19) ^ adw[i - 2] >> 10);

    for (i = 0; i < 64; i++)
    {
        DWORD dw1 = h + (Turn(e, 6) ^ Turn(e, 11) ^ Turn(e, 25)) + ((e & f) ^ (~e & g)) + c_adwRound[i] + adw[i];
        DWORD dw2 = (Turn(a, 2) ^ Turn(a, 13) ^ Turn(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));

        h = g;
        g = f;
        f = e;
        e = d + dw1;
        d = c;
        c = b;
        b = a;
        a = dw1 + dw2;
    }

    adwHash[0] += a;
    adwHash[1] += b;
    adwHash[2] += c;
    adwHash[3] += d;
    adwHash[4] += e;
    adwHash[5] += f;
    adwHash[6] += g;
    adwHash[7] += h;
}

void Sha256_Get(const BYTE *pb, DWORD cb, WCHAR *pszOut)
{
    DWORD adwHash[8] = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };
    BYTE abLast[2 * CB_BLOCK];
    DWORD cbLeft = cb;
    DWORD cbLast;
    DWORD i;

    for (; cbLeft >= CB_BLOCK; cbLeft -= CB_BLOCK, pb += CB_BLOCK)
        AddBlock(adwHash, pb);

    /* A one, zeros, and the length in bits. */
    ZeroMemory(abLast, sizeof(abLast));
    CopyMemory(abLast, pb, cbLeft);
    abLast[cbLeft] = 0x80;
    cbLast = cbLeft < CB_BLOCK - 8 ? CB_BLOCK : 2 * CB_BLOCK;
    abLast[cbLast - 5] = (BYTE)(cb >> 29);
    for (i = 0; i < 4; i++)
        abLast[cbLast - 1 - i] = (BYTE)(cb << 3 >> (8 * i));
    for (i = 0; i < cbLast; i += CB_BLOCK)
        AddBlock(adwHash, abLast + i);

    for (i = 0; i < 64; i++)
        pszOut[i] = L"0123456789abcdef"[adwHash[i / 8] >> (28 - 4 * (i % 8)) & 0x0F];
    pszOut[64] = L'\0';
}
