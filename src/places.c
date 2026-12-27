/*
 * PLACES.C
 *   What Explorer shows on the desktop although no file is there.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "places.h"
#include "openreg.h"
#include "util.h"

typedef struct PLACE {
    const WCHAR *pszId;     /* what Windows calls it */
    BOOL fUserFolder;       /* it has a path, so that File Manager can open it too */
    BOOL fShown;            /* if the user has not said */
} PLACE;

/* In the order of Explorer. */
static const PLACE c_aPlaces[] = {
    { L"{59031a47-3f72-44a7-89c5-5595fe6b30ee}", TRUE,  TRUE  },
    { L"{20D04FE0-3AEA-1069-A2D8-08002B30309D}", FALSE, FALSE },    /* This PC */
    { L"{F02C1A0D-BE21-4350-88B0-7367FC96EF3C}", FALSE, FALSE },    /* Network */
    { L"{645FF040-5081-101B-9F08-00AA002F954E}", FALSE, TRUE  },    /* Recycle Bin */
    { L"{5399E694-6CE5-4D6C-8FCE-1D8870FDCBA0}", FALSE, FALSE }     /* Control Panel */
};

static BOOL GetPlacePath(const PLACE *pPlace, WCHAR *pszPath, UINT cchPath)
{
    WCHAR szFolder[MAX_PATH];

    if (!pPlace->fUserFolder)
    {
        Str_Copy(pszPath, cchPath, L"::");
        Str_Cat(pszPath, cchPath, pPlace->pszId);
        return TRUE;
    }

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, szFolder)))
        return FALSE;
    Str_Copy(pszPath, cchPath, szFolder);
    return TRUE;
}

/* The name as Windows says it, in the user's language. FALSE if this Windows does not have the place. */
static BOOL GetPlaceName(const WCHAR *pszPath, WCHAR *pszName, UINT cchName)
{
    LPITEMIDLIST pidl;
    SHFILEINFOW sfi;

    if (FAILED(SHParseDisplayName(pszPath, NULL, &pidl, 0, NULL)))
        return FALSE;

    if (!SHGetFileInfoW((const WCHAR *)pidl, 0, &sfi, sizeof(sfi), SHGFI_PIDL | SHGFI_DISPLAYNAME))
        sfi.szDisplayName[0] = L'\0';
    CoTaskMemFree(pidl);
    Str_Copy(pszName, cchName, sfi.szDisplayName);
    return pszName[0] != L'\0';
}

BOOL Places_Get(UINT iPlace, WCHAR *pszName, UINT cchName, WCHAR *pszPath, UINT cchPath)
{
    UINT i, cShown = 0;

    for (i = 0; i < ARRAYSIZE(c_aPlaces); i++)
    {
        if (OpenReg_IsPlaceShown(c_aPlaces[i].pszId, c_aPlaces[i].fShown) &&
            GetPlacePath(&c_aPlaces[i], pszPath, cchPath) && GetPlaceName(pszPath, pszName, cchName) && cShown++ == iPlace)
            return TRUE;
    }
    return FALSE;
}
