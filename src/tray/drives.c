/*
 * DRIVES.C
 *   Drives that are plugged in and out.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "drives.h"
#include "notify.h"
#include "sysint.h"
#include "util.h"

#include <dbt.h>
#include <winioctl.h>

/* The value has this name only in newer headers. */
#define BUS_SDCARD  12

/* Neither a right to the drive nor a medium in it is needed to ask how it is connected. */
static HANDLE OpenDrive(int iDrive)
{
    WCHAR szDevice[] = L"\\\\.\\A:";

    szDevice[4] = (WCHAR)(L'A' + iDrive);
    return CreateFileW(szDevice, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
}

static BOOL IsRemovable(int iDrive)
{
    STORAGE_PROPERTY_QUERY query;
    STORAGE_DEVICE_DESCRIPTOR desc;
    HANDLE hDrive = OpenDrive(iDrive);
    DWORD cbDone;
    BOOL fIs = FALSE;

    if (hDrive == INVALID_HANDLE_VALUE)
        return FALSE;

    ZeroMemory(&query, sizeof(query));
    ZeroMemory(&desc, sizeof(desc));
    query.PropertyId = StorageDeviceProperty;
    query.QueryType = PropertyStandardQuery;

    /* A disk on USB says that it is fixed, so the way it is connected decides. */
    if (DeviceIoControl(hDrive, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), &desc, sizeof(desc), &cbDone, NULL))
        fIs = desc.BusType == BusTypeUsb || desc.BusType == BusType1394 || (int)desc.BusType == BUS_SDCARD;

    /* The empty slot of a card reader has a letter as well. */
    if (fIs)
        fIs = DeviceIoControl(hDrive, IOCTL_STORAGE_CHECK_VERIFY2, NULL, 0, NULL, 0, &cbDone, NULL);

    CloseHandle(hDrive);
    return fIs;
}

DWORD Drives_GetRemovable(void)
{
    DWORD dwAll = GetLogicalDrives();
    DWORD dwFound = 0;
    WCHAR szRoot[] = L"A:\\";
    int i;

    for (i = 0; i < 26; i++)
    {
        UINT uType;

        if (!(dwAll & (1u << i)))
            continue;

        szRoot[0] = (WCHAR)(L'A' + i);
        uType = GetDriveTypeW(szRoot);
        if ((uType == DRIVE_REMOVABLE || uType == DRIVE_FIXED) && IsRemovable(i))
            dwFound |= 1u << i;
    }

    return dwFound;
}

void Drives_GetNames(DWORD dwDrives, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szName[] = L"A:";
    int i;

    pszOut[0] = L'\0';
    for (i = 0; i < 26; i++)
    {
        if (!(dwDrives & (1u << i)))
            continue;

        if (pszOut[0] != L'\0')
            Str_Cat(pszOut, cchOut, L", ");
        szName[0] = (WCHAR)(L'A' + i);
        Str_Cat(pszOut, cchOut, szName);
    }
}

void Drives_OnChange(WPARAM wParam, LPARAM lParam)
{
    const DEV_BROADCAST_VOLUME *pdbv = (const DEV_BROADCAST_VOLUME *)lParam;
    WCHAR szNames[128];
    NOTE note;

    /* Explorer tells of it where it is there. */
    if ((wParam != DBT_DEVICEARRIVAL && wParam != DBT_DEVICEREMOVECOMPLETE) || pdbv == NULL || !g_sysint.IsShell())
        return;
    if (pdbv->dbcv_size < FIELD_OFFSET(DEV_BROADCAST_VOLUME, dbcv_flags) + sizeof(pdbv->dbcv_flags) ||
        pdbv->dbcv_devicetype != DBT_DEVTYP_VOLUME || (pdbv->dbcv_flags & DBTF_NET) || pdbv->dbcv_unitmask == 0)
        return;

    Drives_GetNames(pdbv->dbcv_unitmask, szNames, ARRAYSIZE(szNames));

    ZeroMemory(&note, sizeof(note));
    note.dwFlags = NIIF_INFO;
    Str_Copy(note.szTitle, ARRAYSIZE(note.szTitle), Str_Load(IDS_APPTITLE));
    wnsprintfW(note.szText, ARRAYSIZE(note.szText),
        Str_Load(wParam == DBT_DEVICEARRIVAL ? IDS_DRIVECAME : IDS_DRIVEGONE), szNames);

    /* With more than one there is no telling which is meant. */
    if (wParam == DBT_DEVICEARRIVAL && szNames[2] == L'\0')
    {
        Str_Copy(note.szOpen, ARRAYSIZE(note.szOpen), szNames);
        Str_Cat(note.szOpen, ARRAYSIZE(note.szOpen), L"\\");
    }
    Notify_ShowToast(&note);
}
