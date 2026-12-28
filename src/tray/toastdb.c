/*
 * TOASTDB.C
 *   Reads the toasts from the database of Windows, with the SQLite that
 *   is part of Windows 10 and later.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "toastdb.h"
#include "util.h"

#define ROWS_MOST       1000    /* Windows keeps far fewer */
#define ROWS_STEP       32
#define BUSY_MS         500     /* while Windows writes */

/* From sqlite3.h. */
#define SQL_OK          0
#define SQL_ROW         100
#define SQL_DONE        101
#define SQL_READONLY    1

typedef struct SQLDB SQLDB;
typedef struct SQLQUERY SQLQUERY;

/* The names in the DLL, in the order of the functions. */
static const char *const c_apszNames[] = {
    "sqlite3_open_v2", "sqlite3_close_v2", "sqlite3_busy_timeout", "sqlite3_prepare16_v2", "sqlite3_step",
    "sqlite3_finalize", "sqlite3_bind_int64", "sqlite3_bind_text16", "sqlite3_column_int64",
    "sqlite3_column_text16", "sqlite3_column_blob", "sqlite3_column_bytes"
};

static union {
    FARPROC apfn[ARRAYSIZE(c_apszNames)];
    struct {
        int          (WINAPI *Open)(const char *pszFile, SQLDB **ppdb, int fFlags, const char *pszSystem);
        int          (WINAPI *Close)(SQLDB *pdb);
        int          (WINAPI *SetTimeout)(SQLDB *pdb, int nMs);
        int          (WINAPI *Prepare)(SQLDB *pdb, const void *pszSql, int cb, SQLQUERY **ppq, const void **ppTail);
        int          (WINAPI *Step)(SQLQUERY *pq);
        int          (WINAPI *Finalize)(SQLQUERY *pq);
        int          (WINAPI *BindNumber)(SQLQUERY *pq, int i, LONGLONG ll);
        int          (WINAPI *BindText)(SQLQUERY *pq, int i, const void *psz, int cb, void *pfnFree);
        LONGLONG     (WINAPI *GetNumber)(SQLQUERY *pq, int i);
        const WCHAR *(WINAPI *GetText)(SQLQUERY *pq, int i);
        const void  *(WINAPI *GetBytes)(SQLQUERY *pq, int i);
        int          (WINAPI *GetSize)(SQLQUERY *pq, int i);
    } fn;
} s_sql;

/* From the folder of Windows only. Two threads may do this at once; both find the same. */
static BOOL Load(void)
{
    static volatile LONG s_fLoaded;
    WCHAR szPath[MAX_PATH];
    HMODULE hmod;
    UINT i;

    if (s_fLoaded)
        return TRUE;

    if (GetSystemDirectoryW(szPath, MAX_PATH - 20) == 0)
        return FALSE;
    Str_Cat(szPath, ARRAYSIZE(szPath), L"\\winsqlite3.dll");
    hmod = LoadLibraryW(szPath);
    if (hmod == NULL)
        return FALSE;

    for (i = 0; i < ARRAYSIZE(c_apszNames); i++)
    {
        s_sql.apfn[i] = GetProcAddress(hmod, c_apszNames[i]);
        if (s_sql.apfn[i] == NULL)
            return FALSE;
    }

    InterlockedExchange(&s_fLoaded, TRUE);
    return TRUE;
}

static SQLDB *Open(void)
{
    WCHAR szPath[MAX_PATH];
    char szFile[MAX_PATH * 3];
    SQLDB *pdb = NULL;

    if (!Load())
        return NULL;

    ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\Microsoft\\Windows\\Notifications\\wpndatabase.db",
        szPath, ARRAYSIZE(szPath));
    if (WideCharToMultiByte(CP_UTF8, 0, szPath, -1, szFile, sizeof(szFile), NULL, NULL) == 0)
        return NULL;

    if (s_sql.fn.Open(szFile, &pdb, SQL_READONLY, NULL) != SQL_OK)
    {
        s_sql.fn.Close(pdb);
        return NULL;
    }

    s_sql.fn.SetTimeout(pdb, BUSY_MS);
    return pdb;
}

static SQLQUERY *Ask(SQLDB *pdb, const WCHAR *pszSql, UINT uId)
{
    SQLQUERY *pq = NULL;

    if (s_sql.fn.Prepare(pdb, pszSql, -1, &pq, NULL) != SQL_OK)
        return NULL;
    if (uId != 0)
        s_sql.fn.BindNumber(pq, 1, uId);
    return pq;
}

TOASTROW *ToastDb_List(UINT *pcRows)
{
    static const WCHAR c_szSql[] =
        L"SELECT n.Id, h.PrimaryId FROM Notification n JOIN NotificationHandler h ON h.RecordId = n.HandlerId "
        L"WHERE n.Type = 'toast' ORDER BY n.[Order]";
    SQLDB *pdb = Open();
    SQLQUERY *pq = pdb != NULL ? Ask(pdb, c_szSql, 0) : NULL;
    TOASTROW *pRows = NULL;
    TOASTROW *pMore;
    const WCHAR *psz;
    UINT cRows = 0;
    int nStep = SQL_OK;

    if (pq != NULL)
        pRows = Mem_Alloc(ROWS_STEP * sizeof(*pRows));

    while (pRows != NULL && cRows < ROWS_MOST && (nStep = s_sql.fn.Step(pq)) == SQL_ROW)
    {
        if (cRows > 0 && cRows % ROWS_STEP == 0)
        {
            pMore = Mem_Realloc(pRows, (cRows + ROWS_STEP) * sizeof(*pRows));
            if (pMore == NULL)
                break;
            pRows = pMore;
        }

        psz = s_sql.fn.GetText(pq, 1);
        pRows[cRows].uId = (UINT)s_sql.fn.GetNumber(pq, 0);
        Str_Copy(pRows[cRows].szApp, ARRAYSIZE(pRows[cRows].szApp), psz != NULL ? psz : L"");
        cRows++;
    }

    /* Half a list would make the other half new the next time. */
    if (pRows != NULL && nStep != SQL_DONE && cRows < ROWS_MOST)
    {
        Mem_Free(pRows);
        pRows = NULL;
    }

    if (pdb != NULL)
    {
        s_sql.fn.Finalize(pq);
        s_sql.fn.Close(pdb);
    }

    *pcRows = cRows;
    return pRows;
}

/* What a program has sent later for a name in the toast. */
typedef struct VALUES {
    SQLDB *pdb;
    UINT   uId;
} VALUES;

static BOOL GetValue(void *pv, const WCHAR *pszName, WCHAR *pszOut, UINT cchOut)
{
    const VALUES *pValues = pv;
    SQLQUERY *pq = Ask(pValues->pdb, L"SELECT Value FROM NotificationData WHERE NotificationId = ? AND Key = ?",
        pValues->uId);
    const WCHAR *psz = NULL;

    if (pq == NULL)
        return FALSE;

    s_sql.fn.BindText(pq, 2, pszName, -1, NULL);
    if (s_sql.fn.Step(pq) == SQL_ROW)
        psz = s_sql.fn.GetText(pq, 0);
    if (psz != NULL)
        Str_Copy(pszOut, cchOut, psz);
    s_sql.fn.Finalize(pq);
    return psz != NULL;
}

BOOL ToastDb_Get(UINT uId, TOAST *pt)
{
    SQLDB *pdb = Open();
    SQLQUERY *pq;
    VALUES values;
    const void *pvXml;
    BOOL fGot = FALSE;

    if (pdb == NULL)
        return FALSE;

    values.pdb = pdb;
    values.uId = uId;
    pq = Ask(pdb, L"SELECT Payload FROM Notification WHERE Id = ?", uId);
    if (pq != NULL && s_sql.fn.Step(pq) == SQL_ROW)
    {
        pvXml = s_sql.fn.GetBytes(pq, 0);
        fGot = pvXml != NULL && ToastXml_Read(pvXml, (UINT)s_sql.fn.GetSize(pq, 0), pt, GetValue, &values);
    }

    s_sql.fn.Finalize(pq);
    s_sql.fn.Close(pdb);
    return fGot;
}
