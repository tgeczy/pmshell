/*
 * PARCEL.C
 *   Memory handed from a thread to a window: see parcel.h.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "parcel.h"
#include "spin.h"

#define PARCELS_MAX 64          /* under way at the same time */

typedef struct PARCEL {
    HWND  hwnd;
    UINT  uMsg;
    void *pv;                   /* NULL: free */
} PARCEL;

static PARCEL s_aParcels[PARCELS_MAX];
static volatile LONG s_nLock;

static void *Take(HWND hwnd, UINT uMsg, const void *pv)
{
    void *pvFound = NULL;
    int i;

    Spin_Take(&s_nLock);
    for (i = 0; i < PARCELS_MAX && pvFound == NULL; i++)
    {
        PARCEL *pp = &s_aParcels[i];

        if (pp->pv == NULL || pp->hwnd != hwnd || pp->uMsg != uMsg || pp->pv != pv)
            continue;
        pvFound = pp->pv;
        pp->pv = NULL;
    }
    Spin_Give(&s_nLock);
    return pvFound;
}

static BOOL Put(HWND hwnd, UINT uMsg, void *pv)
{
    BOOL fPut = FALSE;
    int i;

    Spin_Take(&s_nLock);
    for (i = 0; i < PARCELS_MAX && !fPut; i++)
    {
        PARCEL *pp = &s_aParcels[i];

        /* A window that went at the wrong moment never takes what was for it. */
        if (pp->pv != NULL && IsWindow(pp->hwnd))
            continue;
        pp->hwnd = hwnd;
        pp->uMsg = uMsg;
        pp->pv = pv;
        fPut = TRUE;
    }
    Spin_Give(&s_nLock);
    return fPut;
}

BOOL Parcel_Post(HWND hwnd, UINT uMsg, WPARAM wParam, void *pv)
{
    if (pv == NULL || !Put(hwnd, uMsg, pv))
        return FALSE;
    if (PostMessageW(hwnd, uMsg, wParam, (LPARAM)pv))
        return TRUE;

    /* If it has been taken all the same, it is not the caller's any more. */
    return Take(hwnd, uMsg, pv) == NULL;
}

void *Parcel_Take(HWND hwnd, UINT uMsg, LPARAM lParam)
{
    return lParam != 0 ? Take(hwnd, uMsg, (const void *)lParam) : NULL;
}
