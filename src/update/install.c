/*
 * INSTALL.C
 *   Puts a new PMShell in the place of this one.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "install.h"
#include "release.h"
#include "unzip.h"
#include "util.h"

#define FILES_MAX       40      /* with our lists */
#define FILES_IN_ZIP    32
#define NAME_CCH        64

#define VERSION_MARK    0xFEEF04BD  /* what the version of a program begins with */
#define VERSION_FORMAT  0x00010000

static const WCHAR c_szInZip[] = L"PMShell/";
static const WCHAR c_szNew[] = L"pmshell-new";
static const WCHAR c_szPrevious[] = L"pmshell-previous";
static const WCHAR c_szProgram[] = L"pmshell.exe";
static const WCHAR c_szFileManager[] = L"winfile.exe";

/*
 * In the folder with the old files: the names of the new ones that no old
 * one made way for, each with a zero after it. By its own name it says
 * whether the files are still changing places, or have done so.
 */
static const WCHAR c_szUnderWay[] = L"underway.lst";
static const WCHAR c_szAdded[] = L"added.lst";

typedef struct FILELIST {
    WCHAR aszNames[FILES_MAX][NAME_CCH];
    UINT  cNames;
} FILELIST;

static WCHAR s_szFolder[MAX_PATH];
static BOOL  s_fDone;

/* ---- The folders ---- */

void Install_SetFolder(const WCHAR *pszFolder)
{
    Str_Copy(s_szFolder, ARRAYSIZE(s_szFolder), pszFolder);
    s_fDone = FALSE;
}

/* A file of PMShell, or with a folder that file in one of ours. */
static BOOL GetPathOf(const WCHAR *pszSub, const WCHAR *pszName, WCHAR *pszOut)
{
    WCHAR szFolder[MAX_PATH];

    if (s_szFolder[0] == L'\0')
    {
        GetModuleFileNameW(NULL, s_szFolder, ARRAYSIZE(s_szFolder) - 1);
        PathRemoveFileSpecW(s_szFolder);
    }
    if (pszSub == NULL)
        return Path_Join(pszOut, MAX_PATH, s_szFolder, pszName);
    return Path_Join(szFolder, ARRAYSIZE(szFolder), s_szFolder, pszSub) && Path_Join(pszOut, MAX_PATH, szFolder, pszName);
}

/* Free it with Mem_Free. NULL if there are more than ever were in a zip of ours. */
static FILELIST *ListFiles(const WCHAR *pszSub)
{
    FILELIST *pfl = Mem_Alloc(sizeof(FILELIST));
    WCHAR szPath[MAX_PATH];
    WIN32_FIND_DATAW wfd;
    HANDLE hFind;
    BOOL fAll = TRUE;

    if (pfl == NULL || !GetPathOf(pszSub, L"*", szPath))
    {
        Mem_Free(pfl);
        return NULL;
    }

    hFind = FindFirstFileW(szPath, &wfd);
    if (hFind == INVALID_HANDLE_VALUE)
        return pfl;
    do
    {
        if (wfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        fAll = pfl->cNames < FILES_MAX && lstrlenW(wfd.cFileName) < NAME_CCH;
        if (fAll)
            Str_Copy(pfl->aszNames[pfl->cNames++], NAME_CCH, wfd.cFileName);
    } while (fAll && FindNextFileW(hFind, &wfd));
    FindClose(hFind);
    if (fAll)
        return pfl;

    Mem_Free(pfl);
    return NULL;
}

/* The files in it, and the folder if nothing else was there. */
static void Remove(const WCHAR *pszSub)
{
    WCHAR szPath[MAX_PATH];
    FILELIST *pfl = ListFiles(pszSub);
    UINT i;

    for (i = 0; pfl != NULL && i < pfl->cNames; i++)
    {
        if (GetPathOf(pszSub, pfl->aszNames[i], szPath))
        {
            SetFileAttributesW(szPath, FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(szPath);
        }
    }
    Mem_Free(pfl);
    if (GetPathOf(NULL, pszSub, szPath))
        RemoveDirectoryW(szPath);
}

static BOOL Make(const WCHAR *pszSub)
{
    WCHAR szPath[MAX_PATH];

    Remove(pszSub);
    return GetPathOf(NULL, pszSub, szPath) &&
        (CreateDirectoryW(szPath, NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
}

static BOOL Move(const WCHAR *pszFromSub, const WCHAR *pszToSub, const WCHAR *pszName)
{
    WCHAR szFrom[MAX_PATH], szTo[MAX_PATH];

    return GetPathOf(pszFromSub, pszName, szFrom) && GetPathOf(pszToSub, pszName, szTo) &&
        MoveFileExW(szFrom, szTo, MOVEFILE_WRITE_THROUGH);
}

static BOOL IsThere(const WCHAR *pszSub, const WCHAR *pszName)
{
    WCHAR szPath[MAX_PATH];

    return GetPathOf(pszSub, pszName, szPath) && GetFileAttributesW(szPath) != INVALID_FILE_ATTRIBUTES;
}

static BOOL Write(const WCHAR *pszSub, const WCHAR *pszName, const void *pv, DWORD cb)
{
    WCHAR szPath[MAX_PATH];
    DWORD cbDone = 0;
    HANDLE hFile;
    BOOL fDone;

    if (!GetPathOf(pszSub, pszName, szPath))
        return FALSE;
    hFile = CreateFileW(szPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return FALSE;

    fDone = WriteFile(hFile, pv, cb, &cbDone, NULL) && cbDone == cb && FlushFileBuffers(hFile);
    return CloseHandle(hFile) && fDone;
}

BOOL Install_NeedsAdmin(void)
{
    BOOL fMay = Make(c_szNew) && Write(c_szNew, c_szProgram, "", 0);
    DWORD dwError = fMay ? 0 : GetLastError();

    Remove(c_szNew);
    return dwError == ERROR_ACCESS_DENIED;
}

/* Beside the folder, for the user to tell somebody. */
static UINT NotWritten(WCHAR *pszAbout)
{
    WCHAR szError[16];

    wnsprintfW(szError, ARRAYSIZE(szError), L" (%u)", GetLastError());
    Str_Cat(pszAbout, MAX_PATH, szError);
    return IDS_UPDATE_NOTWRITTEN;
}

/* ---- Changing places ---- */

static BOOL IsList(const WCHAR *pszName)
{
    return lstrcmpiW(pszName, c_szUnderWay) == 0 || lstrcmpiW(pszName, c_szAdded) == 0;
}

static BOOL RenameList(const WCHAR *pszFrom, const WCHAR *pszTo)
{
    WCHAR szFrom[MAX_PATH], szTo[MAX_PATH];

    return GetPathOf(c_szPrevious, pszFrom, szFrom) && GetPathOf(c_szPrevious, pszTo, szTo) &&
        MoveFileExW(szFrom, szTo, MOVEFILE_WRITE_THROUGH);
}

/* Which of the new files are new altogether, before the first one is moved. */
static BOOL WriteList(const FILELIST *pfl)
{
    WCHAR *pszList = Mem_Alloc(FILES_MAX * NAME_CCH * sizeof(WCHAR));
    UINT cch = 0;
    BOOL fDone;
    UINT i;

    if (pszList == NULL)
        return FALSE;
    for (i = 0; i < pfl->cNames; i++)
    {
        if (!IsThere(NULL, pfl->aszNames[i]))
        {
            Str_Copy(pszList + cch, NAME_CCH, pfl->aszNames[i]);
            cch += (UINT)lstrlenW(pfl->aszNames[i]) + 1;
        }
    }
    fDone = Write(c_szPrevious, c_szUnderWay, pszList, cch * sizeof(WCHAR));
    Mem_Free(pszList);
    return fDone;
}

static void ReadList(FILELIST *pfl)
{
    WCHAR szPath[MAX_PATH];
    WCHAR *pszList = Mem_Alloc((FILES_MAX * NAME_CCH + 1) * sizeof(WCHAR));
    const WCHAR *psz = pszList;
    HANDLE hFile = INVALID_HANDLE_VALUE;
    DWORD cb = 0;

    pfl->cNames = 0;
    if (pszList != NULL && GetPathOf(c_szPrevious, c_szUnderWay, szPath))
        hFile = CreateFileW(szPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (hFile != INVALID_HANDLE_VALUE)
    {
        ReadFile(hFile, pszList, FILES_MAX * NAME_CCH * sizeof(WCHAR), &cb, NULL);
        CloseHandle(hFile);
        for (; psz[0] != L'\0' && pfl->cNames < FILES_MAX; psz += lstrlenW(psz) + 1)
            Str_Copy(pfl->aszNames[pfl->cNames++], NAME_CCH, psz);
    }
    Mem_Free(pszList);
}

/*
 * Everything as it was before, from wherever the files are now. If one
 * cannot be moved the folders and the list stay, for another try.
 */
static BOOL PutBack(void)
{
    WCHAR szNew[MAX_PATH];
    FILELIST *pfl = ListFiles(c_szPrevious);
    BOOL fAll = pfl != NULL;
    UINT i;

    if (GetPathOf(NULL, c_szNew, szNew))
        CreateDirectoryW(szNew, NULL);

    for (i = 0; pfl != NULL && i < pfl->cNames; i++)
    {
        if (!IsList(pfl->aszNames[i]) &&
            ((IsThere(NULL, pfl->aszNames[i]) && !Move(NULL, c_szNew, pfl->aszNames[i])) ||
             !Move(c_szPrevious, NULL, pfl->aszNames[i])))
            fAll = FALSE;
    }

    if (pfl != NULL)
    {
        ReadList(pfl);
        for (i = 0; i < pfl->cNames; i++)
        {
            if (IsThere(NULL, pfl->aszNames[i]) && !Move(NULL, c_szNew, pfl->aszNames[i]))
                fAll = FALSE;
        }
    }
    Mem_Free(pfl);

    if (fAll)
    {
        Remove(c_szPrevious);
        Remove(c_szNew);
    }
    return fAll;
}

/* ---- What is in the zip ---- */

/* A program for as many bits as this one. */
static BOOL IsForUs(const BYTE *pb, DWORD cb)
{
    const IMAGE_DOS_HEADER *pdos = (const IMAGE_DOS_HEADER *)pb;
    const IMAGE_NT_HEADERS *pnt;

    if (cb < sizeof(*pdos) || pdos->e_magic != IMAGE_DOS_SIGNATURE ||
        pdos->e_lfanew < 0 || (DWORD)pdos->e_lfanew > cb || cb - (DWORD)pdos->e_lfanew < sizeof(*pnt))
        return FALSE;

    pnt = (const IMAGE_NT_HEADERS *)(pb + pdos->e_lfanew);
    return pnt->Signature == IMAGE_NT_SIGNATURE &&
        pnt->FileHeader.Machine == (sizeof(void *) == 8 ? IMAGE_FILE_MACHINE_AMD64 : IMAGE_FILE_MACHINE_I386);
}

/* The mark may be in the code as well, so every place that looks like it is tried. */
static BOOL HasVersion(const BYTE *pb, DWORD cb, DWORD dwVersion)
{
    DWORD ib;

    for (ib = 0; ib + sizeof(VS_FIXEDFILEINFO) <= cb; ib += sizeof(DWORD))
    {
        const VS_FIXEDFILEINFO *pvi = (const VS_FIXEDFILEINFO *)(pb + ib);

        if (pvi->dwSignature == VERSION_MARK && pvi->dwStrucVersion == VERSION_FORMAT &&
            RELEASE_VERSION(HIWORD(pvi->dwFileVersionMS), LOWORD(pvi->dwFileVersionMS), HIWORD(pvi->dwFileVersionLS)) == dwVersion)
            return TRUE;
    }
    return FALSE;
}

/* Its name without the folder all are in, or NULL for what does not go beside PMShell. */
static const WCHAR *GetPlainName(const WCHAR *pszInZip)
{
    const WCHAR *pszName = pszInZip + ARRAYSIZE(c_szInZip) - 1;

    if (StrCmpNIW(pszInZip, c_szInZip, ARRAYSIZE(c_szInZip) - 1) != 0 || pszName[0] == L'\0' || pszName[0] == L'.' ||
        lstrlenW(pszName) >= NAME_CCH || StrPBrkW(pszName, L"/\\:*?\"<>|") != NULL)
        return NULL;
    return pszName;
}

UINT Install_Lay(const BYTE *pbZip, DWORD cbZip, DWORD dwVersion, WCHAR *pszAbout)
{
    BOOL fProgram = FALSE, fFileManager = FALSE;
    UINT cFiles = 0;
    UINT idsWrong = 0;
    ZIPENTRY entry;
    UINT i;

    GetPathOf(NULL, L"", pszAbout);
    /* From another time, and still not all in its place. */
    if (IsThere(c_szPrevious, c_szUnderWay) && !PutBack())
        return IDS_UPDATE_HALFWAY;
    if (!Make(c_szNew))
        return NotWritten(pszAbout);

    for (i = 0; idsWrong == 0 && Unzip_GetEntry(pbZip, cbZip, i, &entry); i++)
    {
        const WCHAR *pszName = GetPlainName(entry.szName);
        BYTE *pb;

        if (pszName == NULL)
            continue;

        pb = ++cFiles <= FILES_IN_ZIP ? Unzip_GetFile(pbZip, cbZip, &entry) : NULL;
        if (pb == NULL || IsList(pszName))
            idsWrong = IDS_UPDATE_DAMAGED;
        else if (lstrcmpiW(pszName, c_szProgram) == 0)
        {
            fProgram = IsForUs(pb, entry.cb) && HasVersion(pb, entry.cb, dwVersion);
            idsWrong = fProgram ? 0 : IDS_UPDATE_DAMAGED;
        }
        else if (lstrcmpiW(pszName, c_szFileManager) == 0)
        {
            fFileManager = IsForUs(pb, entry.cb);
            idsWrong = fFileManager ? 0 : IDS_UPDATE_DAMAGED;
        }

        if (idsWrong == 0 && !Write(c_szNew, pszName, pb, entry.cb))
            idsWrong = NotWritten(pszAbout);
        Mem_Free(pb);
    }

    if (idsWrong == 0 && (i != Unzip_Count(pbZip, cbZip) || !(fProgram && fFileManager)))
        idsWrong = IDS_UPDATE_DAMAGED;
    if (idsWrong != 0)
        Remove(c_szNew);
    return idsWrong;
}

/* ---- The update, and the way back ---- */

/* One file, and what it takes the place of. */
static BOOL Exchange(const WCHAR *pszName)
{
    return (!IsThere(NULL, pszName) || Move(NULL, c_szPrevious, pszName)) && Move(c_szNew, NULL, pszName);
}

UINT Install_Swap(WCHAR *pszAbout)
{
    FILELIST *pfl;
    BOOL fAll;
    UINT i;

    /* One from the update before last, of a File Manager that still runs, would be taken for the one that makes way now. */
    if (Make(c_szPrevious) && (pfl = ListFiles(c_szPrevious)) != NULL)
    {
        fAll = pfl->cNames == 0;
        if (!fAll)
            Str_Copy(pszAbout, MAX_PATH, pfl->aszNames[0]);
        Mem_Free(pfl);
        if (!fAll)
        {
            Remove(c_szNew);
            return IDS_UPDATE_INUSE;
        }
    }

    GetPathOf(NULL, L"", pszAbout);
    pfl = ListFiles(c_szNew);
    fAll = pfl != NULL && IsThere(c_szNew, c_szProgram) && IsThere(c_szNew, c_szFileManager) &&
        IsThere(NULL, L"pmshell-previous") && WriteList(pfl);
    if (!fAll)
    {
        Remove(c_szPrevious);
        Remove(c_szNew);
        Mem_Free(pfl);
        return IDS_UPDATE_NOTWRITTEN;
    }

    for (i = 0; fAll && i < pfl->cNames; i++)
    {
        if (lstrcmpiW(pfl->aszNames[i], c_szProgram) != 0 && !Exchange(pfl->aszNames[i]))
        {
            Str_Copy(pszAbout, MAX_PATH, pfl->aszNames[i]);
            fAll = FALSE;
        }
    }
    if (fAll && !Exchange(c_szProgram))
    {
        Str_Copy(pszAbout, MAX_PATH, c_szProgram);
        fAll = FALSE;
    }
    Mem_Free(pfl);

    if (!fAll || !RenameList(c_szUnderWay, c_szAdded))
        return PutBack() ? IDS_UPDATE_INUSE : IDS_UPDATE_HALFWAY;

    Remove(c_szNew);
    s_fDone = TRUE;
    return 0;
}

void Install_TakeAway(void)
{
    Remove(c_szNew);
}

void Install_SetDone(void)
{
    s_fDone = TRUE;
}

BOOL Install_IsDone(void)
{
    return s_fDone;
}

BOOL Install_HasPrevious(void)
{
    return IsThere(c_szPrevious, c_szProgram) && IsThere(c_szPrevious, c_szAdded);
}

BOOL Install_GoBack(void)
{
    s_fDone = FALSE;
    return Install_HasPrevious() && RenameList(c_szAdded, c_szUnderWay) && PutBack();
}

BOOL Install_Recover(void)
{
    /* If the list were still there, PMShell would be started again and again. */
    return IsThere(c_szPrevious, c_szUnderWay) && PutBack() && !IsThere(c_szPrevious, c_szUnderWay);
}

void Install_ForgetPrevious(void)
{
    /* What could not be put back yet is all there is of it. */
    if (IsThere(c_szPrevious, c_szUnderWay))
        return;

    Remove(c_szPrevious);
    Remove(c_szNew);
}
