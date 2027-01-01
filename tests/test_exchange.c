/*
 * TEST_EXCHANGE.C
 *   Program groups of the old Program Managers. The files are put together
 *   here byte by byte, after Microsoft's description of them and not with
 *   what PMShell writes: a reader that only knows its own writer proves
 *   nothing.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "standin.h"
#include "grpread.h"
#include "groupin.h"
#include "groupreg.h"
#include "itemorder.h"
#include "shortcut.h"
#include "startmenu.h"
#include "util.h"
#include "workspace.h"

static BYTE s_ab[2048];
static UINT s_cb;
static BOOL s_fWide;            /* as Windows NT has it: numbers of 32 bits, and Unicode */

static void PutWord(UINT at, UINT u)
{
    s_ab[at] = (BYTE)u;
    s_ab[at + 1] = (BYTE)(u >> 8);
}

static void PutOffset(UINT at, UINT u)
{
    PutWord(at, u);
    if (s_fWide)
        PutWord(at + 2, u >> 16);
}

/* At the end, with its zero. Returns where it is. */
static UINT AddText(const char *psz)
{
    UINT at = s_cb;

    do
    {
        s_ab[s_cb++] = (BYTE)*psz;
        if (s_fWide)
            s_ab[s_cb++] = 0;
    } while (*psz++ != '\0');
    return at;
}

/* The words of a file of Windows 3.1 are 0 together; the one at 4 is there for that. */
static void MakeSumRight(BYTE *pb, UINT cb)
{
    UINT u = 0, at;

    pb[4] = pb[5] = 0;
    for (at = 0; at + 2 <= cb; at += 2)
        u += pb[at] | (UINT)pb[at + 1] << 8;
    u = 0u - u;
    pb[4] = (BYTE)u;
    pb[5] = (BYTE)(u >> 8);
}

static void Finish(void)
{
    if (!s_fWide)
        MakeSumRight(s_ab, s_cb);
}

static void BeginGroup(BOOL fWide, const char *pszTitle, UINT cSlots)
{
    ZeroMemory(s_ab, sizeof(s_ab));
    s_fWide = fWide;
    CopyMemory(s_ab, fWide ? "PMUC" : "PMCC", 4);
    PutWord(fWide ? 48 : 32, cSlots);
    s_cb = fWide ? 56 + 4 * cSlots : 34 + 2 * cSlots;
    PutOffset(fWide ? 36 : 22, AddText(pszTitle));
}

static UINT AddItem(UINT iSlot, int x, int y, const char *pszLabel, const char *pszCommand, const char *pszIcon, UINT iIcon)
{
    UINT at = s_cb;

    s_cb += s_fWide ? 32 : 24;
    PutOffset(s_fWide ? 56 + 4 * iSlot : 34 + 2 * iSlot, at);
    PutOffset(at, (UINT)x);
    PutOffset(at + (s_fWide ? 4 : 2), (UINT)y);
    PutWord(at + (s_fWide ? 14 : 4), iIcon);
    PutOffset(at + (s_fWide ? 20 : 18), AddText(pszLabel));
    PutOffset(at + (s_fWide ? 24 : 20), AddText(pszCommand));
    PutOffset(at + (s_fWide ? 28 : 22), AddText(pszIcon));
    return at;
}

/* A tag; pszText or a word, or nothing if u is 0. */
static void AddTag(UINT uTag, UINT iSlot, const char *pszText, UINT u)
{
    UINT at = s_cb, cbHead = s_fWide ? 12 : 6;

    s_cb += cbHead;
    if (pszText != NULL)
        AddText(pszText);
    else if (u != 0)
    {
        PutWord(s_cb, u);
        s_cb += 2;
    }
    PutWord(at, uTag);
    PutWord(at + (s_fWide ? 4 : 2), iSlot);
    PutWord(at + (s_fWide ? 8 : 4), uTag == 0xFFFF ? 0 : s_cb - at);
}

static void MakeGroup(BOOL fWide)
{
    BeginGroup(fWide, "Speech T\xF6\xF6ls", 3);
    AddItem(0, 96, 2, "Second", "B.EXE /x", "C:\\B.ICO", 7);
    /* The one between them was deleted. */
    AddItem(2, 21, 0, "First", "D:\\WORK\\A.EXE in.txt", "", 0);
    PutOffset(fWide ? 4 : 6, s_cb);
    AddTag(0x8000, 0xFFFF, "PMCC", 0);
    AddTag(0x8101, 2, "C:\\PROGS\\", 0);
    AddTag(0x8102, 2, NULL, 0x0641);
    AddTag(0x8103, 2, NULL, 0);
    AddTag(0xFFFF, 0xFFFF, NULL, 0);
    Finish();
}

static void CheckGroup(void)
{
    GROUPREC *pg;

    CHECK_INT(GrpRead(s_ab, s_cb, 1252, &pg), GRP_READ);
    if (pg == NULL)
        return;
    CHECK_STR(pg->pszTitle, L"Speech T\x00F6\x00F6ls");
    CHECK_INT(pg->cItems, 2);
    CHECK_INT(pg->cBad, 0);

    GroupRec_SortByPlace(pg);
    CHECK_STR(pg->pItems[0].pszLabel, L"First");
    CHECK_STR(pg->pItems[0].pszCommand, L"C:\\PROGS\\A.EXE in.txt");
    CHECK_STR(pg->pItems[0].pszFolder, L"D:\\WORK");
    CHECK_INT(pg->pItems[0].wKey, 0x0641);
    CHECK(pg->pItems[0].fMinimized);
    CHECK_STR(pg->pItems[1].pszCommand, L"B.EXE /x");
    CHECK_STR(pg->pItems[1].pszFolder, L"");
    CHECK_STR(pg->pItems[1].pszIconFile, L"C:\\B.ICO");
    CHECK_INT(pg->pItems[1].iIcon, 7);
    CHECK_INT(pg->pItems[1].wKey, 0);
    CHECK(!pg->pItems[1].fMinimized);
    GroupRec_Free(pg);
}

/* What belongs to the third slot stays with it, although the second one is empty. */
static void a_group_of_windows_31_is_read(void)
{
    MakeGroup(FALSE);
    CheckGroup();
}

static void a_group_of_windows_nt_is_read(void)
{
    MakeGroup(TRUE);
    CheckGroup();
}

/* The file does not say which letters it means. */
static void the_code_page_decides_about_the_letters(void)
{
    GROUPREC *pg;

    BeginGroup(FALSE, "T\xFBz", 0);
    PutOffset(6, s_cb);
    Finish();
    CHECK_INT(GrpRead(s_ab, s_cb, 1250, &pg), GRP_READ);
    CHECK_STR(pg->pszTitle, L"T\x0171z");
    GroupRec_Free(pg);
}

/* Every byte of it in turn is another one, and the end comes too early at every place: nothing is read from outside, and
   nothing hangs. The copy lies at the end of a page, so that one byte too far would be noticed. */
static void a_damaged_group_harms_nobody(void)
{
    BYTE *pbPage = VirtualAlloc(NULL, 2 * 4096, MEM_RESERVE, PAGE_NOACCESS);
    GROUPREC *pg;
    BOOL fWide;
    UINT cb, i;

    CHECK(pbPage != NULL && VirtualAlloc(pbPage, 4096, MEM_COMMIT, PAGE_READWRITE) != NULL);
    for (fWide = FALSE; fWide <= TRUE; fWide++)
    {
        MakeGroup(fWide);
        for (cb = 0; cb <= s_cb; cb++)
        {
            CopyMemory(pbPage + 4096 - cb, s_ab, cb);
            GrpRead(pbPage + 4096 - cb, cb, 1252, &pg);
            GroupRec_Free(pg);
        }
        for (i = 4; i < s_cb; i++)
        {
            BYTE *pb = pbPage + 4096 - s_cb;

            CopyMemory(pb, s_ab, s_cb);
            pb[i] = 0xFF;
            if (!fWide)
                MakeSumRight(pb, s_cb);     /* or all of them would end there */
            GrpRead(pb, s_cb, 1252, &pg);
            GroupRec_Free(pg);
        }
    }
    VirtualFree(pbPage, 0, MEM_RELEASE);

    MakeGroup(FALSE);
    s_ab[40]++;
    CHECK_INT(GrpRead(s_ab, s_cb, 1252, &pg), GRP_DAMAGED);
    CHECK(pg == NULL);
    CHECK_INT(GrpRead((const BYTE *)"[Settings]", 10, 1252, &pg), GRP_NOTONE);
}

/* Ctrl+A or A alone as the key of an item would be lost to every program. */
static void a_key_that_others_need_is_refused(void)
{
    static const struct { UINT uKey, uRead; } c_a[] = { { 0x0641, 0x0641 }, { 0x0241, 0 }, { 0x0041, 0 }, { 0x0600, 0 } };
    GROUPREC *pg;
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_a); i++)
    {
        BeginGroup(FALSE, "Keys", 1);
        AddItem(0, 21, 0, "One", "ONE.EXE", "", 0);
        PutOffset(6, s_cb);
        AddTag(0x8000, 0xFFFF, "PMCC", 0);
        AddTag(0x8102, 0, NULL, c_a[i].uKey);
        AddTag(0xFFFF, 0xFFFF, NULL, 0);
        Finish();
        CHECK_INT(GrpRead(s_ab, s_cb, 1252, &pg), GRP_READ);
        if (pg != NULL)
            CHECK_INT(pg->pItems[0].wKey, c_a[i].uRead);
        GroupRec_Free(pg);
    }
}

/* An item that leads nowhere is counted, and the others come all the same. */
static void one_bad_item_does_not_spoil_the_group(void)
{
    GROUPREC *pg;
    UINT at;

    BeginGroup(FALSE, "Games", 2);
    at = AddItem(0, 21, 0, "Gone", "GONE.EXE", "", 0);
    AddItem(1, 96, 0, "Solitaire", "SOL.EXE", "", 0);
    PutOffset(6, s_cb);
    PutWord(at + 20, 0xFFF0);
    Finish();
    CHECK_INT(GrpRead(s_ab, s_cb, 1252, &pg), GRP_READ);
    CHECK_INT(pg->cItems, 1);
    CHECK_INT(pg->cBad, 1);
    CHECK_STR(pg->pItems[0].pszLabel, L"Solitaire");
    GroupRec_Free(pg);
}

static GROUPITEM *AddTo(GROUPREC *pg, const WCHAR *pszLabel, const WCHAR *pszCommand, const WCHAR *pszIcon)
{
    GROUPITEM *pi = GroupRec_Add(pg);

    CHECK(pi != NULL);
    GroupRec_Set(&pi->pszLabel, pszLabel);
    GroupRec_Set(&pi->pszCommand, pszCommand);
    GroupRec_Set(&pi->pszIconFile, pszIcon);
    return pi;
}

static void only_whole_folders_are_replaced(void)
{
    GROUPREC *pg = GroupRec_New();

    AddTo(pg, L"A", L"C:\\VOICE\\SAY.EXE C:\\VOICE\\A.TXT", L"c:\\voice\\say.ico");
    AddTo(pg, L"B", L"C:\\VOICE2\\SAY.EXE", L"");
    AddTo(pg, L"C", L"CALC.EXE /x", L"C:\\WINDOWS\\CALC.EXE");
    CHECK(GroupIn_Complete(pg));
    CHECK_STR(pg->pItems[2].pszCommand, L"C:\\WINDOWS\\CALC.EXE /x");
    CHECK_INT(GroupIn_ReplaceFolder(pg, L"C:\\VOICE\\", L"D:\\Old Voice"), 1);
    CHECK_STR(pg->pItems[0].pszCommand, L"\"D:\\Old Voice\\SAY.EXE\" C:\\VOICE\\A.TXT");
    CHECK_STR(pg->pItems[0].pszIconFile, L"D:\\Old Voice\\say.ico");
    CHECK_STR(pg->pItems[1].pszCommand, L"C:\\VOICE2\\SAY.EXE");
    CHECK_INT(GroupIn_StateOf(&pg->pItems[1]), ITEM_MISSING);
    GroupRec_Set(&pg->pItems[1].pszIconFile, L"\\\\SERVER\\x.ico");
    CHECK_INT(GroupIn_StateOf(&pg->pItems[1]), ITEM_REMOTE);
    GroupRec_Free(pg);
}

/* One called StartUp never becomes the real one, no name leads out of the folder, and a second import stands beside the
   first. The order is that of the old group. */
static void an_old_group_becomes_a_new_one(void)
{
    GROUPREC *pg = GroupRec_New();
    BOOL afTake[3] = { TRUE, FALSE, TRUE };
    WCHAR szName[MAX_PATH], szFolder[MAX_PATH], szFile[MAX_PATH], szProgram[MAX_PATH], szArgs[MAX_PATH];
    GROUPITEM *pi;
    PMGROUP *pgNew;
    UINT cFailed;

    Fixture_Reset();
    GroupRec_Set(&pg->pszTitle, L"StartUp");
    pi = AddTo(pg, L"..\\Zoo", L"\"Z:\\no such\\zoo.exe\" /a b", L"");
    pi->wKey = 0x064B;
    AddTo(pg, L"Not this", L"x.exe", L"");
    AddTo(pg, L"Ant", L"Z:\\no\\ant.exe", L"");

    CHECK(GroupIn_GetName(pg->pszTitle, szName, ARRAYSIZE(szName)));
    CHECK_STR(szName, L"StartUp (Imported)");
    CHECK(GroupIn_Make(pg, afTake, szName, &cFailed));
    CHECK_INT(cFailed, 0);
    CHECK(StartMenu_FindFolder(szName, FALSE, szFolder, ARRAYSIZE(szFolder)));
    PathCombineW(szFile, szFolder, L".._Zoo.lnk");
    CHECK(Shortcut_GetProgram(szFile, szProgram, ARRAYSIZE(szProgram), szArgs, ARRAYSIZE(szArgs)));
    CHECK_STR(szProgram, L"Z:\\no such\\zoo.exe");
    CHECK_STR(szArgs, L"/a b");
    CHECK_INT(Shortcut_ReadKey(szFile), 0x064B);
    PathCombineW(szFile, szFolder, L"Not this.lnk");
    CHECK(!PathFileExistsW(szFile));

    StartMenu_Scan(&g_model);
    pgNew = Model_FindGroup(&g_model, szName);
    CHECK(pgNew != NULL);
    if (pgNew != NULL)
    {
        ItemOrder_Sort(pgNew);
        CHECK_INT(pgNew->cItems, 2);
        CHECK_STR(pgNew->pItems[0].pszName, L".._Zoo");
    }
    CHECK(GroupIn_GetName(pg->pszTitle, szName, ARRAYSIZE(szName)));
    CHECK_STR(szName, L"StartUp (Imported) (2)");
    GroupRec_Free(pg);
    Fixture_Reset();
}

/* Program Manager of Windows 2000 puts the folder in front of the quote; measured there. */
static void a_command_in_quotes_keeps_its_own_path(void)
{
    GROUPREC *pg;

    BeginGroup(TRUE, "Mail", 1);
    AddItem(0, 21, 0, "Mail", "C:\\WORK\\\"C:\\Program Files\\MAIL.EXE\" /x \"a b\"", "", 0);
    PutOffset(4, s_cb);
    CHECK_INT(GrpRead(s_ab, s_cb, 1252, &pg), GRP_READ);
    CHECK_STR(pg->pItems[0].pszCommand, L"\"C:\\Program Files\\MAIL.EXE\" /x \"a b\"");
    CHECK_STR(pg->pItems[0].pszFolder, L"C:\\WORK");
    GroupRec_Free(pg);
}

/* ---- The registry, and .reg files ---- */

static void WriteBytes(const WCHAR *pszRelative, const void *pv, UINT cb)
{
    HANDLE hFile = CreateFileW(Fixture_Path(pszRelative), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD cbWritten = 0;

    CHECK(hFile != INVALID_HANDLE_VALUE && WriteFile(hFile, pv, cb, &cbWritten, NULL) && cbWritten == cb);
    CloseHandle(hFile);
}

static char s_szReg[16384];

/* The group that has been made as regedit writes it, three spaces and a backslash included. */
static void AddRegValue(void)
{
    char *psz = s_szReg + lstrlenA(s_szReg);
    UINT i;

    psz += wsprintfA(psz, "@=hex:");
    for (i = 0; i < s_cb; i++)
        psz += wsprintfA(psz, "%02x%s%s", s_ab[i], i + 1 < s_cb ? "," : "", i % 20 == 19 && i + 1 < s_cb ? "\\\r\n  " : "");
    lstrcpyA(psz, "\r\n\r\n");
}

static void CheckRegText(const void *pv, UINT cb)
{
    GROUPSOURCE source;

    ZeroMemory(&source, sizeof(source));
    WriteBytes(L"groups.reg", pv, cb);
    CHECK(GroupSource_Add(&source, Fixture_Path(L"groups.reg")));
    CHECK_INT(GroupSource_Read(&source, 1252), 2);
    CHECK_INT(source.cFound, 3);
    if (source.cFound == 3 && source.pFound[0].pg != NULL && source.pFound[2].pg != NULL)
    {
        CHECK_STR(source.pFound[0].pg->pszTitle, L"Speech T\x00F6\x00F6ls");
        CHECK_STR(source.pFound[0].pg->pItems[0].pszCommand, L"C:\\PROGS\\A.EXE in.txt");
        CHECK(!source.pFound[0].fShared);
        CHECK(source.pFound[2].fShared);
    }
    /* Regedit has left this one out: that it was there is known all the same. */
    CHECK(source.cFound < 2 || (source.pFound[1].pg == NULL && lstrcmpW(source.pFound[1].szFile, L"Large") == 0));
    GroupSource_Free(&source);
    DeleteFileW(Fixture_Path(L"groups.reg"));
}

static void groups_come_out_of_a_reg_file(void)
{
    static WCHAR s_szWide[16384];
    int cch;

    MakeGroup(TRUE);
    lstrcpyA(s_szReg, "REGEDIT4\r\n\r\n[HKEY_CURRENT_USER\\Software\\Other]\r\n\"x\"=\"y\"\r\n@=hex:50,4d\r\n\r\n"
        "[HKEY_CURRENT_USER\\UNICODE Program Groups]\r\n\r\n[HKEY_CURRENT_USER\\UNICODE Program Groups\\Speech]\r\n");
    AddRegValue();
    lstrcatA(s_szReg, "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Program Groups\\Large]\r\n\r\n"
        "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Program Groups\\Shared]\r\n");
    AddRegValue();
    CheckRegText(s_szReg, lstrlenA(s_szReg));

    /* The same as Windows 2000 and all since write it. */
    lstrcpyW(s_szWide, L"\xFEFFWindows Registry Editor Version 5.00\r\n");
    cch = lstrlenW(s_szWide);
    cch += MultiByteToWideChar(CP_ACP, 0, s_szReg + 8, -1, s_szWide + cch, ARRAYSIZE(s_szWide) - cch) - 1;
    CheckRegText(s_szWide, cch * sizeof(WCHAR));
}

/* ---- The dialog ---- */

static BOOL IsChecked(HWND hwndDlg, int idList, int i)
{
    return ListView_GetCheckState(GetDlgItem(hwndDlg, idList), i) != 0;
}

/* The program lies in another folder today. When that is said, it is ready, and checked by itself. */
static void ReplaceAndImport(HWND hwndDlg)
{
    HWND hwndGroups = GetDlgItem(hwndDlg, IDC_IMPORT_GROUPS);

    CHECK(GetFocus() == hwndGroups);
    CHECK_INT(Dialog_EntryCount(hwndDlg, IDC_IMPORT_GROUPS), 1);
    CHECK_STR(Dialog_GetEntry(hwndDlg, IDC_IMPORT_GROUPS, 0), L"Voices; 2 items, 0 ready");
    CHECK(!IsChecked(hwndDlg, IDC_IMPORT_GROUPS, 0));
    CHECK_INT(Dialog_EntryCount(hwndDlg, IDC_IMPORT_ITEMS), 2);
    CHECK_STR(Dialog_GetEntry(hwndDlg, IDC_IMPORT_ITEMS, 0), L"Say; program not found; C:\\VOICE\\SAY.EXE hello");
    CHECK(!IsChecked(hwndDlg, IDC_IMPORT_ITEMS, 0));

    /* A group that is checked all the same does not come empty. */
    ListView_SetCheckState(hwndGroups, 0, TRUE);
    CHECK(IsChecked(hwndDlg, IDC_IMPORT_ITEMS, 1));

    /* What is checked by hand stays so when a folder is replaced, and so does what is not. */
    Dialog_SetText(hwndDlg, IDC_IMPORT_FROM, L"C:\\VOICE");
    Dialog_SetText(hwndDlg, IDC_IMPORT_TO, L"C:\\VOICE");
    SendMessageW(hwndDlg, WM_COMMAND, IDC_IMPORT_REPLACE, 0);
    CHECK(IsChecked(hwndDlg, IDC_IMPORT_GROUPS, 0));
    CHECK(IsChecked(hwndDlg, IDC_IMPORT_ITEMS, 1));
    ListView_SetCheckState(GetDlgItem(hwndDlg, IDC_IMPORT_ITEMS), 0, FALSE);
    ListView_SetCheckState(GetDlgItem(hwndDlg, IDC_IMPORT_ITEMS), 1, FALSE);
    ListView_SetCheckState(hwndGroups, 0, FALSE);

    Dialog_SetText(hwndDlg, IDC_IMPORT_FROM, L"C:\\VOICE");
    Dialog_SetText(hwndDlg, IDC_IMPORT_TO, Fixture_Path(L"now"));
    SendMessageW(hwndDlg, WM_COMMAND, IDC_IMPORT_REPLACE, 0);
    CHECK(IsChecked(hwndDlg, IDC_IMPORT_GROUPS, 0));
    CHECK(IsChecked(hwndDlg, IDC_IMPORT_ITEMS, 0));
    CHECK(!IsChecked(hwndDlg, IDC_IMPORT_ITEMS, 1));
    CHECK(!Fixture_Exists(L"user\\Voices"));
    Dialog_Press(hwndDlg, IDOK);
}

static void GiveUp(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void (*s_pfnPreview)(HWND hwndDlg);

static void FromFiles(HWND hwndDlg)
{
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_IMPORT_FROMFILES));
    CHECK(IsDlgButtonChecked(hwndDlg, IDC_IMPORT_FROMFILES) == BST_CHECKED);
    OnNextDialog(s_pfnPreview);
    Dialog_Press(hwndDlg, IDOK);
}

static void FromRegistry(HWND hwndDlg)
{
    CheckRadioButton(hwndDlg, IDC_IMPORT_FROMFILES, IDC_IMPORT_FROMREG, IDC_IMPORT_FROMREG);
    if (s_pfnPreview != NULL)
        OnNextDialog(s_pfnPreview);
    Dialog_Press(hwndDlg, IDOK);
}

static void SeeRegistry(HWND hwndDlg)
{
    CHECK_INT(Dialog_EntryCount(hwndDlg, IDC_IMPORT_GROUPS), 1);
    CHECK(StrStrW(Dialog_GetEntry(hwndDlg, IDC_IMPORT_GROUPS, 0), L"Speech T\x00F6\x00F6ls; 2 items") != NULL);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void groups_come_out_of_the_registry(void)
{
    WCHAR szKey[64], szGroup[96];
    HKEY hKey = NULL;

    Fixture_Reset();
    Workspace_Reload(NULL, FALSE);
    wsprintfW(szKey, L"Software\\PMShell-tests-%lu", GetCurrentProcessId());
    wsprintfW(szGroup, L"%s\\Speech", szKey);

    /* On most computers there are none. */
    s_pfnPreview = NULL;
    OnNextDialog(FromRegistry);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_IMPORT, 0);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"no old program groups in the registry") != NULL);

    MakeGroup(TRUE);
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER, szGroup, 0, NULL, REG_OPTION_VOLATILE, KEY_ALL_ACCESS, NULL, &hKey, NULL) ==
        ERROR_SUCCESS);
    CHECK(RegSetValueExW(hKey, NULL, 0, REG_BINARY, s_ab, s_cb) == ERROR_SUCCESS);
    RegCloseKey(hKey);
    g_outside.pszOldGroups = szKey;
    s_pfnPreview = SeeRegistry;
    OnNextDialog(FromRegistry);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_IMPORT, 0);
    CHECK(DialogCameUp());

    g_outside.pszOldGroups = NULL;
    RegDeleteKeyW(HKEY_CURRENT_USER, szGroup);
    RegDeleteKeyW(HKEY_CURRENT_USER, szKey);
    Fixture_Reset();
}

static void an_old_program_manager_is_imported(void)
{
    static const char c_szList[] = "[Settings]\r\nWindow=1 2 3 4 1\r\nOrder= 2 1 \r\n\r\n[Groups]\r\n"
        "Group1=C:\\WINDOWS\\GONE.GRP\r\nGroup2=C:\\WINDOWS\\VOICES.GRP\r\n";
    WCHAR szFile[MAX_PATH];
    PMGROUP *pg;

    Fixture_Reset();
    Workspace_Reload(NULL, FALSE);
    CreateDirectoryW(Fixture_Path(L"old"), NULL);
    CreateDirectoryW(Fixture_Path(L"now"), NULL);
    WriteBytes(L"now\\SAY.EXE", "MZ", 2);
    BeginGroup(FALSE, "Voices", 2);
    AddItem(0, 21, 0, "Say", "C:\\VOICE\\SAY.EXE hello", "", 0);
    AddItem(1, 96, 0, "Sing", "C:\\VOICE\\SING.EXE", "", 0);
    PutOffset(6, s_cb);
    Finish();
    WriteBytes(L"old\\VOICES.GRP", s_ab, s_cb);
    WriteBytes(L"old\\PROGMAN.INI", c_szList, sizeof(c_szList) - 1);
    Str_Copy(szFile, ARRAYSIZE(szFile), Fixture_Path(L"old\\PROGMAN.INI"));
    g_outside.pszGroupsPicked = szFile;

    /* Who gives up has changed nothing. */
    s_pfnPreview = GiveUp;
    OnNextDialog(FromFiles);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_IMPORT, 0);
    CHECK(DialogCameUp());
    CHECK(!Fixture_Exists(L"user\\Voices"));

    s_pfnPreview = ReplaceAndImport;
    OnNextDialog(FromFiles);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_IMPORT, 0);
    CHECK(DialogCameUp());
    CHECK(Fixture_Exists(L"user\\Voices\\Say.lnk"));
    CHECK(!Fixture_Exists(L"user\\Voices\\Sing.lnk"));
    pg = Workspace_GetActive();
    CHECK(pg != NULL);
    if (pg != NULL)
        CHECK_STR(pg->pszName, L"Voices");

    g_outside.pszGroupsPicked = NULL;
    DeleteFileW(Fixture_Path(L"old\\PROGMAN.INI"));
    DeleteFileW(Fixture_Path(L"old\\VOICES.GRP"));
    DeleteFileW(Fixture_Path(L"now\\SAY.EXE"));
    RemoveDirectoryW(Fixture_Path(L"old"));
    RemoveDirectoryW(Fixture_Path(L"now"));
    Fixture_Reset();
}

/* A name alone is not looked for, a path that is too long is not cut short, and nobody loses a key to an old group. */
static void odd_items_are_made_right_or_not_at_all(void)
{
    GROUPREC *pg = GroupRec_New();
    BOOL afTake[3] = { TRUE, TRUE, TRUE };
    WCHAR szLong[400], szProgram[MAX_PATH], szArgs[MAX_PATH];
    GROUPITEM *pi;
    UINT i, cFailed;

    Fixture_Reset();
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Mine.lnk"), L"notepad.exe"));
    AddTo(pg, L"Bare", L"NO-SUCH.EXE /x", L"");
    pi = AddTo(pg, L"Long", L"C:\\A.EXE", L"");
    for (i = 0; i < ARRAYSIZE(szLong) - 1; i++)
        szLong[i] = i < 3 ? L"C:\\"[i] : i % 50 == 0 ? L'\\' : L'a';
    szLong[i] = L'\0';
    GroupRec_Set(&pi->pszFolder, szLong);
    AddTo(pg, L"Empty drive", L"A:\\SETUP.EXE", L"");
    CHECK_INT(GroupIn_StateOf(&pg->pItems[0]), ITEM_BARE);
    CHECK_INT(GroupIn_StateOf(&pg->pItems[2]), ITEM_MISSING);

    CHECK(GroupIn_Make(pg, afTake, L"Odd", &cFailed));
    CHECK_INT(cFailed, 2);
    CHECK(!Fixture_Exists(L"user\\Odd\\Long.lnk"));
    CHECK(!Fixture_Exists(L"user\\Odd\\Bare.lnk"));
    CHECK(Fixture_Exists(L"user\\Odd\\Empty drive.lnk"));

    /* One that Windows knows is told to be found, and is that one. */
    GroupRec_Set(&pg->pItems[0].pszCommand, L"NOTEPAD.EXE /x");
    CHECK_INT(GroupIn_StateOf(&pg->pItems[0]), ITEM_FOUND);
    CHECK(GroupIn_FindBare(&pg->pItems[0], szLong));
    afTake[1] = afTake[2] = FALSE;
    CHECK(GroupIn_Make(pg, afTake, L"Found", &cFailed));
    CHECK(Shortcut_GetProgram(Fixture_Path(L"user\\Found\\Bare.lnk"), szProgram, ARRAYSIZE(szProgram), szArgs, ARRAYSIZE(szArgs)));
    CHECK(lstrcmpiW(szProgram, szLong) == 0);
    CHECK_STR(szArgs, L"/x");
    GroupRec_Free(pg);
    Fixture_Reset();
}

void Tests_Exchange(void)
{
    Test_Suite("Groups of the old Program Managers");

    RUN(a_group_of_windows_31_is_read);
    RUN(a_group_of_windows_nt_is_read);
    RUN(the_code_page_decides_about_the_letters);
    RUN(a_damaged_group_harms_nobody);
    RUN(a_key_that_others_need_is_refused);
    RUN(one_bad_item_does_not_spoil_the_group);
    RUN(only_whole_folders_are_replaced);
    RUN(an_old_group_becomes_a_new_one);
    RUN(an_old_program_manager_is_imported);
    RUN(odd_items_are_made_right_or_not_at_all);
    RUN(a_command_in_quotes_keeps_its_own_path);
    RUN(groups_come_out_of_a_reg_file);
    RUN(groups_come_out_of_the_registry);
}
