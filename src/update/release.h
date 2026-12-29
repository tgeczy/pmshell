/*
 * RELEASE.H
 *   Which release of PMShell is the newest one for this computer, and
 *   whether it is worth telling. It is judged by the names of its files:
 *   a tag can be moved, and says nothing about the processor.
 *
 *   Every PMShell from 0.5 on looks for just these, so they can never
 *   change again:
 *   - The address, and a zip pmshell-A.B.C-32bit.zip, -64bit.zip or, from
 *     0.5.3 on, -arm64.zip at one of the ten newest releases, no part of its version above 1023.
 *   - In the zip, 32 MB at most and packed the plain way, the folder
 *     PMShell with up to 32 files and no folder in it: pmshell.exe with
 *     the version of the zip in its version resource, winfile.exe, both
 *     for the processor the zip says, and others with names of less than
 *     64 characters that begin with no dot.
 *   - From 0.6 on, in the notes of a release, a line "## In short" and
 *     under it, up to the next line that begins with #, what is new in
 *     that version only, as plain text: it is shown as it is.
 *   - What handover.h says, and the two lists of install.c.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "sha256.h"

#define RELEASE_HOST        L"api.github.com"
#define RELEASE_PATH        L"/repos/tgeczy/pmshell/releases?per_page=10"
/* The kind of zip this PMShell came from: what stands in its name after the version, and the processor of its programs. */
#if defined(_M_ARM64) || defined(__aarch64__)
#define RELEASE_KIND        L"arm64"
#define RELEASE_MACHINE     IMAGE_FILE_MACHINE_ARM64
#elif defined(_WIN64)
#define RELEASE_KIND        L"64bit"
#define RELEASE_MACHINE     IMAGE_FILE_MACHINE_AMD64
#else
#define RELEASE_KIND        L"32bit"
#define RELEASE_MACHINE     IMAGE_FILE_MACHINE_I386
#endif

#define RELEASE_DOWNLOADS   L"https://github.com/tgeczy/pmshell/releases/download/"

typedef struct RELEASE {
    DWORD dwVersion;                /* see Release_ParseVersion */
    DWORD cbZip;
    WCHAR szVersion[16];            /* "0.5.0" */
    WCHAR szUrl[256];               /* of the zip */
    WCHAR szDigest[SHA256_CCH];     /* of the zip, or "" if GitHub does not say */
} RELEASE;

/* A version as one number, larger for a later one. */
#define RELEASE_VERSION(nMajor, nMinor, nPatch) \
    ((DWORD)(nMajor) << 20 | (DWORD)(nMinor) << 10 | (DWORD)(nPatch))

/* "0.5.0" as a number that is larger for a later one; 0 if it is no version. pszEnd: what follows it. */
DWORD Release_ParseVersion(const WCHAR *psz, const WCHAR *pszEnd);

/*
 * The newest release that has a zip of this kind, such as RELEASE_KIND, from
 * the list GitHub gives. FALSE if there is none, or it is not such a list.
 */
BOOL  Release_FindNewest(const char *pchJson, DWORD cbJson, const WCHAR *pszKind, RELEASE *pr);

#define RELEASE_NEWS_CCH    8192

/*
 * What is new in short in all releases with a zip of this kind that are
 * later than this version, each under its own. "" if none of them says it.
 */
void  Release_GetNews(const char *pchJson, DWORD cbJson, const WCHAR *pszKind, DWORD dwVersion,
    WCHAR *pszOut, UINT cchOut);

/*
 * TRUE if it should be offered to who has this version. pszDigest is that
 * of the zip it came from: one that was replaced within the same release
 * is offered too. "" for a PMShell that was not installed by an update,
 * of which nobody can tell.
 */
BOOL  Release_IsNews(const RELEASE *pr, DWORD dwVersion, const WCHAR *pszDigest);
