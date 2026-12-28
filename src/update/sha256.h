/*
 * SHA256.H
 *   The checksum GitHub gives for each file of a release. Windows XP has
 *   it only with a service pack, and newer ones in another library each.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define SHA256_CCH  65

/* As 64 small hexadecimal digits. */
void Sha256_Get(const BYTE *pb, DWORD cb, WCHAR *pszOut);
