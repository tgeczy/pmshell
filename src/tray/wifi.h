/*
 * WIFI.H
 *   The wireless networks in reach, and joining one. It takes no rights of
 *   an administrator: Windows lets every user add a network.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define WIFI_PASSWORD   65      /* 63 characters, or 64 digits, and the end */

/* Sent to the window of Wifi_Begin; wParam is one of these. */
#define WM_WIFI     (WM_APP + 12)
enum {
    WIFI_LOOKED,        /* it has looked for networks: list them again */
    WIFI_JOINED,
    WIFI_REFUSED,       /* it could not join; lParam: TRUE if the password may be wrong */
    WIFI_CHANGED        /* the connection came or went by itself */
};

/* What a network asks for. */
enum { WIFI_OPEN, WIFI_ASKS_PASSWORD, WIFI_ASKS_MORE };     /* the last: a user name or a certificate */

typedef struct WIFINET {
    WCHAR szName[64];
    BYTE  abName[32];           /* as it is sent, which need not be text */
    UINT  cbName;
    WCHAR szProfile[256];       /* what Windows has kept for it; "" if it is new */
    int   nAsks;
    int   nAuth;                /* DOT11_AUTH_ALGORITHM */
    int   nCipher;              /* DOT11_CIPHER_ALGORITHM */
    UINT  uSignal;              /* percent */
    BOOL  fOldKey;              /* WEP, whose keys are shorter than a password */
    BOOL  fJoined;
} WIFINET;

/* FALSE if the computer has no wireless, or it is not running. */
BOOL Wifi_IsThere(void);

/* The same, and from then on the window is told; only one at a time. */
BOOL Wifi_Begin(HWND hwndTold);
void Wifi_End(void);

/* Takes some seconds; then WIFI_LOOKED. */
void Wifi_Look(void);

/*
 * Those with a name, the joined one first, then by signal; for Mem_Free.
 * NULL if Windows does not tell: *pfDenied is TRUE if it is for want of the
 * right to know the location, which Windows 11 wants for this.
 */
WIFINET *Wifi_List(UINT *pcNets, BOOL *pfDenied);

/* FALSE if it cannot even be tried; else WIFI_JOINED or WIFI_REFUSED comes. pszPassword: NULL for one that is known. */
BOOL Wifi_Join(const WIFINET *pn, const WCHAR *pszPassword);

/* After WIFI_REFUSED: a network that was not known before is forgotten again, and one that was has its old password back. */
void Wifi_DropNew(void);

BOOL Wifi_Leave(void);
BOOL Wifi_Forget(const WIFINET *pn);

/* The profile Windows wants for a new network, in XML. FALSE if it does not fit. */
BOOL Wifi_MakeProfile(const WIFINET *pn, const WCHAR *pszPassword, WCHAR *pszOut, UINT cchOut);
