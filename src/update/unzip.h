/*
 * UNZIP.H
 *   Takes the files out of a zip that is in memory. The shell can open one
 *   too, but shows a window over it, and does not say how it went.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

typedef struct ZIPENTRY {
    WCHAR szName[128];      /* as it is in the zip, with a / after each folder */
    DWORD cb;               /* how large the file is */
    DWORD dwCrc;
    DWORD cbPacked;
    DWORD ibLocal;          /* where in the zip it is described once more, before its bytes */
    WORD  wMethod;
} ZIPENTRY;

/* How many entries there are to be; 0 for what is no zip. */
UINT Unzip_Count(const BYTE *pbZip, DWORD cbZip);

/* The entries one after the other, from 0. FALSE after the last one, and where the list of them is damaged. */
BOOL Unzip_GetEntry(const BYTE *pbZip, DWORD cbZip, UINT iEntry, ZIPENTRY *pze);

/* The file itself, checked against its checksum. NULL if anything is wrong. Free it with Mem_Free. */
BYTE *Unzip_GetFile(const BYTE *pbZip, DWORD cbZip, const ZIPENTRY *pze);
