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
#include "exportplan.h"
#include "grpread.h"
#include "grpwrite.h"
#include "groupin.h"
#include "groupfolder.h"
#include "groupreg.h"
#include "importplan.h"
#include "regtext.h"
#include "itemorder.h"
#include "shortcut.h"
#include "settings.h"
#include "startmenu.h"
#include "util.h"
#include "wizard.h"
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

static int StateOf(const GROUPITEM *pi)
{
    TAKEITEM take;

    ZeroMemory(&take, sizeof(take));
    CHECK(GroupIn_LookAt(pi, &take));
    Mem_Free(take.pszProgram);
    return take.nState;
}

static BOOL MakeThem(const GROUPREC *pg, const BOOL *pfTake, const WCHAR *pszName, UINT *pcFailed)
{
    TAKEITEM aTake[8];
    UINT i, cMade;
    BOOL fDone;

    ZeroMemory(aTake, sizeof(aTake));
    for (i = 0; i < pg->cItems; i++)
    {
        GroupIn_LookAt(&pg->pItems[i], &aTake[i]);
        aTake[i].fTake = pfTake[i];
    }
    fDone = GroupIn_Make(pg, aTake, pszName, &cMade, pcFailed);
    for (i = 0; i < pg->cItems; i++)
        Mem_Free(aTake[i].pszProgram);
    return fDone;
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
    CHECK_INT(StateOf(&pg->pItems[1]), ITEM_MISSING);
    GroupRec_Set(&pg->pItems[1].pszIconFile, L"\\\\SERVER\\x.ico");
    CHECK_INT(StateOf(&pg->pItems[1]), ITEM_REMOTE);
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
    CHECK(MakeThem(pg, afTake, szName, &cFailed));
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

/* A byte changed at each place, and an end at each place: the copy lies at the end of a page. */
static void a_damaged_reg_file_harms_nobody(void)
{
    static WCHAR s_szWide[16384];
    BYTE *pbPage = VirtualAlloc(NULL, 17 * 4096, MEM_RESERVE, PAGE_NOACCESS);
    GROUPSOURCE source;
    UINT cb, i;
    int iForm;

    CHECK(pbPage != NULL && VirtualAlloc(pbPage, 16 * 4096, MEM_COMMIT, PAGE_READWRITE) != NULL);
    BeginGroup(TRUE, "G", 1);
    AddItem(0, 21, 0, "I", "I.EXE", "", 0);
    PutOffset(4, s_cb);
    lstrcpyA(s_szReg, "REGEDIT4\r\n\r\n[HKEY_CURRENT_USER\\UNICODE Program Groups\\G]\r\n");
    AddRegValue();
    for (iForm = 0; iForm < 2; iForm++)
    {
        const BYTE *pbAll = iForm == 0 ? (const BYTE *)s_szReg : (const BYTE *)s_szWide;

        if (iForm == 1)
        {
            lstrcpyW(s_szWide, L"\xFEFFWindows Registry Editor Version 5.00\r\n");
            i = lstrlenW(s_szWide);
            MultiByteToWideChar(CP_ACP, 0, s_szReg + 8, -1, s_szWide + i, ARRAYSIZE(s_szWide) - i);
        }
        cb = iForm == 0 ? (UINT)lstrlenA(s_szReg) : (UINT)(lstrlenW(s_szWide) * sizeof(WCHAR));
        for (i = 0; i < 2 * cb; i++)
        {
            UINT cbNow = i < cb ? i : cb;
            BYTE *pb = pbPage + 16 * 4096 - cbNow;

            CopyMemory(pb, pbAll, cbNow);
            if (i >= cb)
                pb[i - cb] = i % 3 == 0 ? 0xFF : i % 3 == 1 ? 0 : ',';
            ZeroMemory(&source, sizeof(source));
            if (RegText_IsOne(pb, cbNow))
                RegText_AddGroups(&source, pb, cbNow);
            GroupSource_Read(&source, 1252);
            GroupSource_Free(&source);
        }
    }
    VirtualFree(pbPage, 0, MEM_RELEASE);
}

/* ---- What is here already ---- */

static BYTE *CopyOfGroup(void)
{
    BYTE *pb = Mem_Alloc(s_cb);

    CopyMemory(pb, s_ab, s_cb);
    return pb;
}

/*
 * The group is here with two items. Added to it, what is the same is left
 * out, what has only the name gets a number and is told, and the order that
 * the user has given the group goes on. As a new group nothing is left out.
 */
static void what_is_here_already_is_not_doubled(void)
{
    GROUPSOURCE source;
    IMPORTPLAN plan;
    IMPORTDONE done;
    WCHAR sz[2048];
    PMGROUP *pg;

    Fixture_Reset();
    CreateDirectoryW(Fixture_Path(L"user\\Tools"), NULL);
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Tools\\Same.lnk"), L"notepad.exe a.txt"));
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Tools\\Name.lnk"), L"notepad.exe mine.txt"));
    Workspace_Reload(NULL, FALSE);
    pg = Model_FindAny(L"Tools");
    CHECK(pg != NULL);
    if (pg == NULL)
        return;
    ItemOrder_Set(pg, ITEMS_BYHAND);
    ItemOrder_Sort(pg);
    Settings_SaveItemPlaces(pg->pszRel, pg->pItems, pg->cItems);

    BeginGroup(TRUE, "TOOLS", 4);
    AddItem(0, 21, 0, "same", "NOTEPAD.EXE a.txt", "", 0);
    AddItem(1, 96, 0, "Name", "NOTEPAD.EXE theirs.txt", "", 0);
    AddItem(2, 171, 0, "A new one", "NOTEPAD.EXE new.txt", "", 0);
    AddItem(3, 246, 0, "A new one", "NOTEPAD.EXE new.txt", "", 0);
    PutOffset(4, s_cb);
    ZeroMemory(&source, sizeof(source));
    ZeroMemory(&plan, sizeof(plan));
    CHECK(GroupSource_AddBytes(&source, L"TOOLS", CopyOfGroup(), s_cb, FALSE));
    GroupSource_Read(&source, 1252);
    CHECK(Plan_Make(&plan, &source));
    CHECK_INT(plan.cGroups, 1);
    CHECK_STR(plan.pGroups[0].szName, L"TOOLS (2)");
    CHECK(plan.pGroups[0].fHere);
    CHECK_INT(plan.pGroups[0].pItems[0].nTwin, TWIN_NONE);
    CHECK_INT(plan.pGroups[0].pItems[3].nTwin, TWIN_SAME);

    Plan_SetAdd(&plan, TRUE);
    CHECK_INT(plan.pGroups[0].pItems[0].nTwin, TWIN_SAME);
    CHECK_INT(plan.pGroups[0].pItems[1].nTwin, TWIN_NAME);
    Plan_TakeGroup(&plan, 0, TRUE);
    CHECK(!plan.pGroups[0].pItems[0].fTake);
    CHECK(plan.pGroups[0].pItems[1].fTake);
    Plan_Describe(&plan, sz, ARRAYSIZE(sz));
    CHECK(StrStrW(sz, L"TOOLS: 2 items, added to the group that is here.") != NULL);
    CHECK(StrStrW(sz, L"2 items are here already and are left out.") != NULL);
    CHECK(StrStrW(sz, L"1 item has the name of another one and gets a number.") != NULL);

    Plan_Do(&plan, &done);
    CHECK_INT(done.cAdded, 1);
    CHECK_INT(done.cItems, 2);
    CHECK_INT(done.cSame, 2);
    CHECK(Fixture_Exists(L"user\\Tools\\Name (2).lnk"));
    CHECK(!Fixture_Exists(L"user\\Tools\\same (2).lnk"));
    Plan_Free(&plan);
    GroupSource_Free(&source);

    Workspace_Reload(NULL, FALSE);
    pg = Model_FindAny(L"Tools");
    CHECK(pg != NULL && pg->cItems == 4 && lstrcmpW(pg->pItems[3].pszName, L"A new one") == 0);
    Fixture_Reset();
}

/* ---- The wizard ---- */

static BOOL IsChecked(HWND hwndDlg, int idList, int i)
{
    return ListView_GetCheckState(GetDlgItem(hwndDlg, idList), i) != 0;
}

/* Presses a button of the wizard, and returns the page that is there then. */
#define WIZ_BACK    0x3023
#define WIZ_NEXT    0x3024
#define WIZ_FINISH  0x3025
static HWND Go(HWND hwndSheet, int idButton, UINT idExpected)
{
    HWND hwndPage;

    SendMessageW(hwndSheet, WM_COMMAND, MAKEWPARAM(idButton, BN_CLICKED), (LPARAM)GetDlgItem(hwndSheet, idButton));
    hwndPage = (HWND)SendMessageW(hwndSheet, PSM_GETCURRENTPAGEHWND, 0, 0);
    if (idExpected != 0)
        CHECK_INT(Wizard_IdOf(hwndPage), idExpected);
    return hwndPage;
}

static const WCHAR *PageText(HWND hwndPage)
{
    static WCHAR s_sz[4096];

    GetDlgItemTextW(hwndPage, IDC_WIZ_TEXT, s_sz, ARRAYSIZE(s_sz));
    return s_sz;
}

/* The program lies in another folder today. When that is said, it is ready, and checked by itself. */
static void ReplaceAndImport(HWND hwndSheet)
{
    HWND hwndPage = Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_GROUPS);
    HWND hwndGroups = GetDlgItem(hwndPage, IDC_IMPORT_GROUPS);

    CHECK(GetFocus() == hwndGroups);
    CHECK_INT(Dialog_EntryCount(hwndPage, IDC_IMPORT_GROUPS), 1);
    CHECK_STR(Dialog_GetEntry(hwndPage, IDC_IMPORT_GROUPS, 0), L"Voices; 2 items, 0 ready");
    CHECK(!IsChecked(hwndPage, IDC_IMPORT_GROUPS, 0));

    /* With nothing checked it stays here and says so; a group that is checked does not come empty. */
    Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_GROUPS);
    CHECK(StrStrW(g_outside.szMessage, L"No group is checked") != NULL);
    ListView_SetCheckState(hwndGroups, 0, TRUE);
    hwndPage = Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_ITEMS);
    CHECK_INT(Dialog_EntryCount(hwndPage, IDC_IMPORT_ITEMS), 2);
    CHECK_STR(Dialog_GetEntry(hwndPage, IDC_IMPORT_ITEMS, 0), L"Say; program not found; C:\\VOICE\\SAY.EXE hello");
    CHECK(IsChecked(hwndPage, IDC_IMPORT_ITEMS, 0));
    CHECK(IsChecked(hwndPage, IDC_IMPORT_ITEMS, 1));

    /* What is checked by hand stays so when a folder is replaced, and so does what is not. */
    ListView_SetCheckState(GetDlgItem(hwndPage, IDC_IMPORT_ITEMS), 0, FALSE);
    ListView_SetCheckState(GetDlgItem(hwndPage, IDC_IMPORT_ITEMS), 1, FALSE);
    Dialog_SetText(hwndPage, IDC_IMPORT_FROM, L"C:\\VOICE");
    Dialog_SetText(hwndPage, IDC_IMPORT_TO, Fixture_Path(L"now"));
    SendMessageW(hwndPage, WM_COMMAND, IDC_IMPORT_REPLACE, 0);
    CHECK(IsChecked(hwndPage, IDC_IMPORT_ITEMS, 0));
    CHECK(!IsChecked(hwndPage, IDC_IMPORT_ITEMS, 1));

    hwndPage = Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_READY);
    CHECK(GetFocus() == GetDlgItem(hwndPage, IDC_WIZ_TEXT));
    CHECK(StrStrW(PageText(hwndPage), L"Voices: 1 item, a new group.") != NULL);
    CHECK(!Fixture_Exists(L"user\\Voices"));
    hwndPage = Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_DONE);
    CHECK(StrStrW(PageText(hwndPage), L"1 new group was made.\r\n1 item was imported.") != NULL);
    Go(hwndSheet, WIZ_FINISH, 0);
}

static void GiveUp(HWND hwndSheet)
{
    Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_GROUPS);
    Dialog_Press(hwndSheet, IDCANCEL);
}

static void NothingThere(HWND hwndSheet)
{
    HWND hwndPage = (HWND)SendMessageW(hwndSheet, PSM_GETCURRENTPAGEHWND, 0, 0);

    CHECK(GetFocus() == GetDlgItem(hwndPage, IDC_IMPORT_FROMFILES));
    CheckRadioButton(hwndPage, IDC_IMPORT_FROMFILES, IDC_IMPORT_FROMREG, IDC_IMPORT_FROMREG);
    Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_FROM);
    Dialog_Press(hwndSheet, IDCANCEL);
}

/* From the registry the old ones may be deleted, if all of a group has come along: No is the answer unless one says Yes. */
static void FromRegistry(HWND hwndSheet)
{
    HWND hwndPage = (HWND)SendMessageW(hwndSheet, PSM_GETCURRENTPAGEHWND, 0, 0);

    CheckRadioButton(hwndPage, IDC_IMPORT_FROMFILES, IDC_IMPORT_FROMREG, IDC_IMPORT_FROMREG);
    hwndPage = Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_GROUPS);
    CHECK_INT(Dialog_EntryCount(hwndPage, IDC_IMPORT_GROUPS), 1);
    CHECK(StrStrW(Dialog_GetEntry(hwndPage, IDC_IMPORT_GROUPS, 0), L"Mail; 1 item") != NULL);
    ListView_SetCheckState(GetDlgItem(hwndPage, IDC_IMPORT_GROUPS), 0, TRUE);

    /* The second time the group is here already, and there is a page more. */
    if (Fixture_Exists(L"user\\Mail"))
        Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_HERE);
    Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_ITEMS);
    Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_READY);
    Go(hwndSheet, WIZ_NEXT, DLG_IMPORT_DONE);
    Go(hwndSheet, WIZ_FINISH, 0);
}

static void groups_come_out_of_the_registry(void)
{
    WCHAR szKey[64], szGroup[96];
    HKEY hKey = NULL;
    int i;

    Fixture_Reset();
    Workspace_Reload(NULL, FALSE);
    wsprintfW(szKey, L"Software\\PMShell-tests-%lu", GetCurrentProcessId());
    wsprintfW(szGroup, L"%s\\Mail", szKey);

    /* On most computers there are none. */
    OnNextDialog(NothingThere);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_IMPORT, 0);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"no old program groups in the registry") != NULL);

    BeginGroup(TRUE, "Mail", 1);
    AddItem(0, 21, 0, "Mail", "Z:\\no\\MAIL.EXE", "", 0);
    PutOffset(4, s_cb);
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER, szGroup, 0, NULL, REG_OPTION_VOLATILE, KEY_ALL_ACCESS, NULL, &hKey, NULL) ==
        ERROR_SUCCESS);
    CHECK(RegSetValueExW(hKey, NULL, 0, REG_BINARY, s_ab, s_cb) == ERROR_SUCCESS);
    RegCloseKey(hKey);
    g_outside.pszOldGroups = szKey;
    for (i = 0; i < 2; i++)
    {
        g_outside.nAnswer = i == 0 ? IDNO : IDYES;
        OnNextDialog(FromRegistry);
        SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_IMPORT, 0);
        CHECK(DialogCameUp());
        CHECK(StrStrW(g_outside.szMessage, L"Delete the original import data?") != NULL);
        CHECK(StrStrW(g_outside.szMessage, L": Mail") != NULL);
        CHECK_INT(g_outside.cOldGroupsDeleted, i);
        CHECK(Fixture_Exists(i == 0 ? L"user\\Mail\\Mail.lnk" : L"user\\Mail (2)\\Mail.lnk"));
        if (i == 1)
            CHECK_STR(g_outside.szOldGroup, L"Mail");
        if (i == 0)
            g_outside.pszOldGroups = szKey;
    }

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
    OnNextDialog(GiveUp);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_IMPORT, 0);
    CHECK(DialogCameUp());
    CHECK(!Fixture_Exists(L"user\\Voices"));

    OnNextDialog(ReplaceAndImport);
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
    CHECK_INT(StateOf(&pg->pItems[0]), ITEM_BARE);
    CHECK_INT(StateOf(&pg->pItems[2]), ITEM_MISSING);

    CHECK(MakeThem(pg, afTake, L"Odd", &cFailed));
    CHECK_INT(cFailed, 2);
    CHECK(!Fixture_Exists(L"user\\Odd\\Long.lnk"));
    CHECK(!Fixture_Exists(L"user\\Odd\\Bare.lnk"));
    CHECK(Fixture_Exists(L"user\\Odd\\Empty drive.lnk"));

    /* One that Windows knows is told to be found, and is that one. */
    GroupRec_Set(&pg->pItems[0].pszCommand, L"NOTEPAD.EXE /x");
    CHECK_INT(StateOf(&pg->pItems[0]), ITEM_FOUND);
    Shortcut_FindProgram(L"NOTEPAD.EXE", szLong, ARRAYSIZE(szLong));
    afTake[1] = afTake[2] = FALSE;
    CHECK(MakeThem(pg, afTake, L"Found", &cFailed));
    CHECK(Shortcut_GetProgram(Fixture_Path(L"user\\Found\\Bare.lnk"), szProgram, ARRAYSIZE(szProgram), szArgs, ARRAYSIZE(szArgs)));
    CHECK(lstrcmpiW(szProgram, szLong) == 0);
    CHECK_STR(szArgs, L"/x");
    GroupRec_Free(pg);
    Fixture_Reset();
}

/* Two old groups go into one that is here: what the first has brought is known to the second. */
static void two_old_groups_of_one_name_make_nothing_double(void)
{
    WCHAR szProgram[MAX_PATH], szOther[MAX_PATH];
    GROUPSOURCE source;
    IMPORTPLAN plan;
    IMPORTDONE done;
    PMGROUP *pg;
    UINT i;

    Fixture_Reset();
    CreateDirectoryW(Fixture_Path(L"user\\Tools"), NULL);
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Tools\\Zebra.lnk"), L"notepad.exe z.txt"));
    Workspace_Reload(NULL, FALSE);
    pg = Model_FindAny(L"Tools");
    ItemOrder_Set(pg, ITEMS_BYHAND);
    Settings_SaveItemPlaces(pg->pszRel, pg->pItems, pg->cItems);

    GetWindowsDirectoryW(szOther, ARRAYSIZE(szOther));
    wnsprintfW(szProgram, ARRAYSIZE(szProgram), L"%s\\notepad.exe n.txt", szOther);
    ZeroMemory(&source, sizeof(source));
    ZeroMemory(&plan, sizeof(plan));
    for (i = 0; i < 2; i++)
    {
        GROUPREC *pgOld = GroupRec_New();
        GROUPITEM *pi = AddTo(pgOld, L"Notes", szProgram, L"");

        pi->wKey = i == 0 ? 0x064B : 0x064C;
        pi = AddTo(pgOld, i == 0 ? L"First" : L"Notes", szProgram, L"");
        pi->wKey = 0x064C;

        /* The same but for the folder it starts in: that is another one. */
        if (i == 1)
            GroupRec_Set(&pi->pszFolder, L"C:\\Elsewhere");
        GroupRec_Set(&pgOld->pszTitle, L"Tools");
        CHECK(GroupSource_AddReady(&source, pgOld));
    }
    CHECK(Plan_Make(&plan, &source));
    Plan_SetAdd(&plan, TRUE);
    CHECK_INT(plan.pGroups[1].pItems[0].nTwin, TWIN_SAME);
    CHECK_INT(plan.pGroups[1].pItems[1].nTwin, TWIN_NAME);
    CHECK(!plan.pGroups[1].pItems[0].fTake && plan.pGroups[1].pItems[1].fTake);

    /* A key goes to one that is taken. */
    CHECK(plan.pGroups[1].pg->pItems[1].fKeyTaken);
    Plan_TakeItem(&plan, 0, 1, FALSE);
    Plan_SettleKeys(&plan);
    CHECK_INT(plan.pGroups[1].pg->pItems[1].wKey, 0x064C);

    /* A group that is left out stays out, and what was unchecked is so after going back and forth. */
    Plan_SetAdd(&plan, FALSE);
    Plan_SetAdd(&plan, TRUE);
    CHECK(!plan.pGroups[0].pItems[1].fTake);

    Plan_Do(&plan, &done);
    CHECK_INT(done.cItems, 2);
    CHECK_INT(done.cAdded, 2);
    Plan_Free(&plan);
    GroupSource_Free(&source);
    Workspace_Reload(NULL, FALSE);
    pg = Model_FindAny(L"Tools");
    CHECK(pg != NULL && pg->cItems == 3);
    if (pg != NULL && pg->cItems == 3)
    {
        CHECK_STR(pg->pItems[0].pszName, L"Zebra");
        CHECK_STR(pg->pItems[1].pszName, L"Notes");
        CHECK_STR(pg->pItems[2].pszName, L"Notes (2)");
    }
    Fixture_Reset();
}

/* ---- Writing ---- */

/* A folder that an export has made. Nothing outside the folder of this run is ever touched. */
static void DeleteOutput(const WCHAR *pszFolder)
{
    WCHAR szFolder[MAX_PATH], szFile[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;

    Str_Copy(szFolder, ARRAYSIZE(szFolder), pszFolder);
    if (StrStrIW(szFolder, Fixture_Folder()) != szFolder || lstrlenW(szFolder) <= lstrlenW(Fixture_Folder()))
        return;
    PathCombineW(szFile, szFolder, L"*");
    hFind = FindFirstFileW(szFile, &fd);
    while (hFind != INVALID_HANDLE_VALUE)
    {
        PathCombineW(szFile, szFolder, fd.cFileName);
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            DeleteFileW(szFile);
        else if (lstrcmpW(fd.cFileName, L".") != 0 && lstrcmpW(fd.cFileName, L"..") != 0)
            DeleteOutput(szFile);
        if (!FindNextFileW(hFind, &fd))
            break;
    }
    if (hFind != INVALID_HANDLE_VALUE)
        FindClose(hFind);
    RemoveDirectoryW(szFolder);
}

static UINT WordAt(const BYTE *pb, UINT at)
{
    return pb[at] | (UINT)pb[at + 1] << 8;
}

/* Byte by byte after Microsoft's description, not with our own reader. */
static void a_group_is_written_as_windows_31_has_it(void)
{
    static const GRPFORMAT c_format = { FALSE, 1252, 0xFFF0 };
    GROUPREC *pg = GroupRec_New();
    GROUPITEM *pi = AddTo(pg, L"Say", L"C:\\PROGS\\SAY.EXE hello", L"C:\\PROGS\\SAY.EXE");
    UINT cb = 0, cTaken = 0, at, i, u = 0;
    BYTE *pb;

    GroupRec_Set(&pi->pszFolder, L"D:\\WORK");
    pi->wKey = 0x064B;
    pi->fMinimized = TRUE;
    pi->iIcon = 3;
    pb = GrpWrite(pg, L"T\x00F6ne", 0, 0, &c_format, &cb, &cTaken, NULL);
    CHECK(pb != NULL && cb > 100);
    if (pb == NULL || cb <= 100)
        return;
    CHECK_INT(cTaken, 1);
    for (i = 0; i + 2 <= cb; i += 2)
        u += WordAt(pb, i);
    CHECK_INT(u & 0xFFFF, 0);
    CHECK_INT(cb % 2, 0);
    CHECK(StrCmpNA((const char *)pb, "PMCC", 4) == 0);
    CHECK(lstrcmpA((const char *)pb + WordAt(pb, 22), "T\xF6ne") == 0);
    CHECK_INT(WordAt(pb, 32), 1);
    at = WordAt(pb, 34);
    CHECK_INT(WordAt(pb, at), 21);
    CHECK_INT(WordAt(pb, at + 4), 3);
    CHECK_INT(WordAt(pb, at + 6), 12);
    CHECK_INT(WordAt(pb, WordAt(pb, at + 12) + 4), 32);
    CHECK_INT(WordAt(pb, at + 14), WordAt(pb, at + 12) + 12);
    CHECK_INT(WordAt(pb, at + 16), WordAt(pb, at + 14) + WordAt(pb, at + 8));
    CHECK(lstrcmpA((const char *)pb + WordAt(pb, at + 18), "Say") == 0);
    CHECK(lstrcmpA((const char *)pb + WordAt(pb, at + 20), "D:\\WORK\\SAY.EXE hello") == 0);
    CHECK(lstrcmpA((const char *)pb + WordAt(pb, at + 22), "C:\\PROGS\\SAY.EXE") == 0);

    /* The tags: whose it is, the folder of the program, the key, minimized, and the end. */
    at = WordAt(pb, 6);
    CHECK(WordAt(pb, at) == 0x8000 && WordAt(pb, at + 2) == 0xFFFF && WordAt(pb, at + 4) == 10);
    CHECK(StrCmpNA((const char *)pb + at + 6, "PMCC", 4) == 0);
    at += 10;
    CHECK(WordAt(pb, at) == 0x8101 && WordAt(pb, at + 2) == 0 && lstrcmpA((const char *)pb + at + 6, "C:\\PROGS\\") == 0);
    at += WordAt(pb, at + 4);
    CHECK(WordAt(pb, at) == 0x8102 && WordAt(pb, at + 4) == 8 && WordAt(pb, at + 6) == 0x064B);
    at += 8;
    CHECK(WordAt(pb, at) == 0x8103 && WordAt(pb, at + 4) == 6);
    at += 6;
    CHECK(WordAt(pb, at) == 0xFFFF && WordAt(pb, at + 4) == 0 && at + 6 == cb);
    Mem_Free(pb);

    /* A letter that is not there is not made into one that looks like it. */
    GroupRec_Set(&pi->pszLabel, L"T\x0171z");
    CHECK_INT(GrpWrite_CheckItem(pi, &c_format), GRPITEM_LETTERS);
    GroupRec_Free(pg);
}

/* In a folder with a space only ".exe" and the like say where the program ends; and "Games" is not the folder of both. */
static void every_command_comes_back_as_it_was(void)
{
    static const WCHAR *const c_apsz[][2] = {
        { L"C:\\WINNT\\compmgmt.msc /s", L"C:\\Documents and Settings\\x" },
        { L"C:\\WINNT\\notepad.exe a b", L"C:\\Documents and Settings\\x" },
        { L"\"C:\\Program Files\\A B\\c.exe\" \"d e.txt\"", L"D:\\" },
        { L"C:\\WINNT\\notepad.exe", L"c:\\winnt" },
        { L"C:\\x.exe", L"" }
    };
    static const GRPFORMAT c_aFormats[] = { { TRUE, 0, REGGROUP_MOST }, { FALSE, 1252, 0xFFF0 } };
    UINT i, j, cb, cTaken;

    for (j = 0; j < ARRAYSIZE(c_aFormats); j++)
    {
        GROUPREC *pg = GroupRec_New(), *pgBack = NULL;
        BYTE *pb;

        for (i = 0; i < ARRAYSIZE(c_apsz); i++)
            GroupRec_Set(&AddTo(pg, L"x", c_apsz[i][0], L"C:\\x.exe")->pszFolder, c_apsz[i][1]);
        pb = GrpWrite(pg, L"All", 0, 0, &c_aFormats[j], &cb, &cTaken, NULL);
        CHECK(pb != NULL && GrpRead(pb, cb, 1252, &pgBack) == GRP_READ);
        CHECK(pgBack != NULL && pgBack->cItems == ARRAYSIZE(c_apsz));
        for (i = 0; pgBack != NULL && i < pgBack->cItems; i++)
            CHECK(GroupRec_IsSameCommand(pgBack->pItems[i].pszCommand, c_apsz[i][0]));
        for (i = 0; pgBack != NULL && i < 2 && i < pgBack->cItems; i++)
            CHECK_STR(pgBack->pItems[i].pszFolder, c_apsz[i][1]);
        GroupRec_Free(pgBack);
        GroupRec_Free(pg);
        Mem_Free(pb);
    }
}

/* Out of the Start Menu into files and back, in all three ways; 60 items are two old groups, and the order stays. */
static void what_is_exported_can_be_imported(void)
{
    int nFormat;
    UINT i;

    Fixture_Reset();
    CreateDirectoryW(Fixture_Path(L"user\\Large"), NULL);
    CreateDirectoryW(Fixture_Path(L"out"), NULL);
    for (i = 0; i < 60; i++)
    {
        WCHAR szFile[64], szCommand[64];

        wsprintfW(szFile, L"user\\Large\\Item %02u.lnk", 59 - i);
        wsprintfW(szCommand, L"notepad.exe %u.txt", i);
        CHECK(Shortcut_Create(Fixture_Path(szFile), szCommand));
    }
    CHECK(WritePrivateProfileStringW(L"InternetShortcut", L"URL", L"http://example.com/", Fixture_Path(L"user\\Large\\Web.url")));
    Workspace_Reload(NULL, FALSE);

    for (nFormat = EXPORT_FOLDER; nFormat <= EXPORT_GRP; nFormat++)
    {
        EXPORTPLAN plan;
        EXPORTDONE done;
        GROUPSOURCE source;
        WCHAR sz[2048], szFile[MAX_PATH];
        UINT cItems = 0;

        ZeroMemory(&plan, sizeof(plan));
        CHECK(Export_Begin(&plan, Model_FindAny(L"Large")));
        CHECK_INT(Export_CountTaken(&plan), 1);
        plan.nFormat = nFormat;
        Str_Copy(plan.szFolder, ARRAYSIZE(plan.szFolder), Fixture_Path(L"out"));
        CHECK(Export_Read(&plan));
        CHECK_INT(plan.cItems, nFormat == EXPORT_FOLDER ? 61 : 60);
        CHECK_INT(plan.cNoProgram, nFormat == EXPORT_FOLDER ? 0 : 1);
        Export_Describe(&plan, sz, ARRAYSIZE(sz));
        CHECK((StrStrW(sz, L"Large is too large for one old group and becomes ") != NULL) == (nFormat != EXPORT_FOLDER));
        Export_Do(&plan, &done);
        CHECK(done.fDone);
        CHECK_INT(done.cItems, plan.cItems);

        ZeroMemory(&source, sizeof(source));
        if (nFormat == EXPORT_FOLDER)
            CHECK(GroupFolder_AddGroups(&source, done.szFolder));
        else
        {
            PathCombineW(szFile, done.szFolder, nFormat == EXPORT_REG ? L"PMShell Groups.reg" : L"PROGMAN.INI");
            CHECK(GroupSource_Add(&source, szFile));
        }
        GroupSource_Read(&source, 1252);
        CHECK(nFormat == EXPORT_FOLDER ? source.cFound == 1 : source.cFound >= 2);
        for (i = 0; i < source.cFound; i++)
        {
            CHECK(source.pFound[i].pg != NULL && source.pFound[i].pg->cItems <= (nFormat == EXPORT_FOLDER ? 61u : 50u));
            if (source.pFound[i].pg != NULL)
                cItems += source.pFound[i].pg->cItems;
        }
        CHECK_INT(cItems, plan.cItems);
        if (source.cFound > 0 && source.pFound[0].pg != NULL && source.pFound[0].pg->cItems > 2)
        {
            CHECK_STR(source.pFound[0].pg->pszTitle, L"Large");
            CHECK_STR(source.pFound[0].pg->pItems[1].pszLabel, L"Item 01");
            CHECK(StrStrW(source.pFound[0].pg->pItems[1].pszCommand, L" 58.txt") != NULL);
        }

        /* As a folder it all comes back, with what is no program. */
        if (nFormat == EXPORT_FOLDER)
        {
            IMPORTPLAN back;
            IMPORTDONE come;

            ZeroMemory(&back, sizeof(back));
            CHECK(Plan_Make(&back, &source));
            Plan_TakeGroup(&back, 0, TRUE);
            Plan_Do(&back, &come);
            CHECK_INT(come.cItems, 61);
            CHECK(Fixture_Exists(L"user\\Large (2)\\Web.url"));
            CHECK(Fixture_Exists(L"user\\Large (2)\\Item 59.lnk"));
            Plan_Free(&back);
        }
        GroupSource_Free(&source);
        Export_Free(&plan);
        DeleteOutput(done.szFolder);
    }
    RemoveDirectoryW(Fixture_Path(L"out"));
    Fixture_Reset();
}

/* "Large (2)" is there already: in the registry two with one name would be one. */
static void the_parts_of_a_large_group_have_names_of_their_own(void)
{
    WCHAR szFile[MAX_PATH];
    EXPORTPLAN plan;
    EXPORTDONE done;
    GROUPSOURCE source;
    UINT i;

    Fixture_Reset();
    CreateDirectoryW(Fixture_Path(L"user\\Large"), NULL);
    CreateDirectoryW(Fixture_Path(L"user\\Large (2)"), NULL);
    CreateDirectoryW(Fixture_Path(L"out"), NULL);
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Large (2)\\One.lnk"), L"notepad.exe"));
    for (i = 0; i < 51; i++)
    {
        wsprintfW(szFile, L"user\\Large\\Item %02u.lnk", i);
        CHECK(Shortcut_Create(Fixture_Path(szFile), L"notepad.exe"));
    }
    Workspace_Reload(NULL, FALSE);

    ZeroMemory(&plan, sizeof(plan));
    CHECK(Export_Begin(&plan, Model_FindAny(L"Large")));
    for (i = 0; i < plan.cGroups; i++)
        if (lstrcmpW(plan.pGroups[i].pszName, L"Large (2)") == 0)
            plan.pGroups[i].fTake = TRUE;
    plan.nFormat = EXPORT_REG;
    Str_Copy(plan.szFolder, ARRAYSIZE(plan.szFolder), Fixture_Path(L"out"));
    CHECK(Export_Read(&plan));
    Export_Do(&plan, &done);
    CHECK(done.fDone);

    ZeroMemory(&source, sizeof(source));
    PathCombineW(szFile, done.szFolder, L"PMShell Groups.reg");
    CHECK(GroupSource_Add(&source, szFile));
    CHECK_INT(source.cFound, 3);
    if (source.cFound == 3)
    {
        CHECK_STR(source.pFound[0].szFile, L"Large");
        CHECK_STR(source.pFound[1].szFile, L"Large (3)");
        CHECK_STR(source.pFound[2].szFile, L"Large (2)");
    }
    GroupSource_Free(&source);
    Export_Free(&plan);
    DeleteOutput(Fixture_Path(L"out"));
    Fixture_Reset();
}

/* With a real key, in the place where the keyboard is: a field of several lines would keep Enter for itself. */
static HWND PressEnter(HWND hwndSheet, UINT idExpected)
{
    HWND hwndPage;
    MSG msg;

    PostMessageW(GetFocus(), WM_KEYDOWN, VK_RETURN, 0);
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
    {
        if (msg.message != WM_TIMER && !PropSheet_IsDialogMessage(hwndSheet, &msg))
            DispatchMessageW(&msg);
    }
    hwndPage = (HWND)SendMessageW(hwndSheet, PSM_GETCURRENTPAGEHWND, 0, 0);
    CHECK_INT(Wizard_IdOf(hwndPage), (int)idExpected);
    return hwndPage;
}

static void WalkExport(HWND hwndSheet)
{
    HWND hwndPage = Go(hwndSheet, WIZ_NEXT, DLG_EXPORT_GROUPS);

    CHECK(GetFocus() == GetDlgItem(hwndPage, IDC_EXPORT_GROUPS));
    SendMessageW(hwndPage, WM_COMMAND, IDC_EXPORT_ALL, 0);
    hwndPage = Go(hwndSheet, WIZ_NEXT, DLG_EXPORT_WHERE);
    Dialog_SetText(hwndPage, IDC_EXPORT_FOLDER, L"no such folder");
    Go(hwndSheet, WIZ_NEXT, DLG_EXPORT_WHERE);
    CHECK(StrStrW(g_outside.szMessage, L"There is no such folder") != NULL);
    Dialog_SetText(hwndPage, IDC_EXPORT_FOLDER, Fixture_Path(L"out"));
    hwndPage = Go(hwndSheet, WIZ_NEXT, DLG_EXPORT_READY);
    CHECK(GetFocus() == GetDlgItem(hwndPage, IDC_WIZ_TEXT));
    CHECK(StrStrW(PageText(hwndPage), L"Nothing has been written yet.") != NULL);
    CHECK(!Fixture_Exists(L"out\\PMShell Groups"));
    hwndPage = PressEnter(hwndSheet, DLG_EXPORT_DONE);
    CHECK(StrStrW(PageText(hwndPage), L"They are in ") != NULL);
    CheckDlgButton(hwndPage, IDC_EXPORT_OPEN, BST_UNCHECKED);
    Go(hwndSheet, WIZ_FINISH, 0);
}

static void the_export_wizard_goes_from_page_to_page(void)
{
    Fixture_Reset();
    CreateDirectoryW(Fixture_Path(L"out"), NULL);
    CreateDirectoryW(Fixture_Path(L"user\\Games"), NULL);
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Games\\Solitaire.lnk"), L"notepad.exe"));
    Workspace_Reload(NULL, FALSE);
    OnNextDialog(WalkExport);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_EXPORT, 0);
    CHECK(DialogCameUp());
    CHECK(Fixture_Exists(L"out\\PMShell Groups\\Games\\Solitaire.lnk"));
    DeleteOutput(Fixture_Path(L"out"));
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
    RUN(a_damaged_reg_file_harms_nobody);
    RUN(what_is_here_already_is_not_doubled);
    RUN(two_old_groups_of_one_name_make_nothing_double);
    RUN(a_group_is_written_as_windows_31_has_it);
    RUN(the_parts_of_a_large_group_have_names_of_their_own);
    RUN(every_command_comes_back_as_it_was);
    RUN(what_is_exported_can_be_imported);
    RUN(the_export_wizard_goes_from_page_to_page);
}
