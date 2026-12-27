/*
 * SCREENS.C
 *   Which screens Windows shows its picture on.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "screens.h"
#include "util.h"

/* From wingdi.h and winuser.h, for Windows 7 and later. */
#define DATABASE_CURRENT    0x00000004
#define APPLY               0x00000080
#define PATH_BYTES          72          /* DISPLAYCONFIG_PATH_INFO */
#define MODE_BYTES          64          /* DISPLAYCONFIG_MODE_INFO */

typedef LONG (WINAPI *GETSIZESPROC)(UINT32 fFlags, UINT32 *pcPaths, UINT32 *pcModes);
typedef LONG (WINAPI *QUERYPROC)(UINT32 fFlags, UINT32 *pcPaths, void *pPaths, UINT32 *pcModes, void *pModes, int *pnTopology);
typedef LONG (WINAPI *SETPROC)(UINT32 cPaths, void *pPaths, UINT32 cModes, void *pModes, UINT32 fFlags);

/* The names Windows has for them, by SCREENS_*: the same number asks and answers. */
static const int c_anTopology[SCREENS_CHOICES] = { 1, 2, 4, 8 };

static FARPROC Find(const char *pszName)
{
    return GetProcAddress(GetModuleHandleW(L"user32.dll"), pszName);
}

BOOL Screens_CanChoose(void)
{
    return Find("SetDisplayConfig") != NULL;
}

int Screens_Get(void)
{
    GETSIZESPROC pfnGetSizes = (GETSIZESPROC)(void *)Find("GetDisplayConfigBufferSizes");
    QUERYPROC pfnQuery = (QUERYPROC)(void *)Find("QueryDisplayConfig");
    UINT32 cPaths = 0;
    UINT32 cModes = 0;
    BYTE *pb;
    int nTopology = 0;
    int i;

    if (pfnGetSizes == NULL || pfnQuery == NULL || pfnGetSizes(DATABASE_CURRENT, &cPaths, &cModes) != ERROR_SUCCESS)
        return -1;

    /* What the paths and modes say is not needed, but Windows wants to say it. */
    pb = Mem_Alloc((SIZE_T)cPaths * PATH_BYTES + (SIZE_T)cModes * MODE_BYTES + 1);
    if (pb == NULL)
        return -1;

    if (pfnQuery(DATABASE_CURRENT, &cPaths, pb + (SIZE_T)cModes * MODE_BYTES, &cModes, pb, &nTopology) != ERROR_SUCCESS)
        nTopology = 0;
    Mem_Free(pb);

    for (i = 0; i < SCREENS_CHOICES; i++)
    {
        if (c_anTopology[i] == nTopology)
            return i;
    }

    return -1;
}

BOOL Screens_Set(int nChoice)
{
    SETPROC pfnSet = (SETPROC)(void *)Find("SetDisplayConfig");

    return pfnSet != NULL && nChoice >= 0 && nChoice < SCREENS_CHOICES &&
        pfnSet(0, NULL, 0, NULL, APPLY | (UINT32)c_anTopology[nChoice]) == ERROR_SUCCESS;
}
