/*
 * TEST_UPDATE.C
 *   Looking for a newer PMShell: reading the list of releases, the
 *   checksum and the zip. Nothing here goes to the network.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "crash.h"
#include "install.h"
#include "json.h"
#include "release.h"
#include "settings.h"
#include "sha256.h"
#include "shell.h"
#include "logon.h"
#include "notify.h"
#include "sysint.h"
#include "textdlg.h"
#include "unzip.h"
#include "update.h"
#include "version.h"
#include "util.h"

#include <sddl.h>

/* ---- The list of releases ---- */

#define DIGEST_A    "37e8ca0538caefce39d6eae58ba9434a6af80b9e216c973a8d403ec17ccc3d67"
#define DIGEST_B    "b45d0fd10027a41fd1e50fc1ca660242559e65f773fb61380f26127a5b3cb4f5"
#define PLACE       "https://github.com/tgeczy/pmshell/releases/download/"

/* As GitHub gives them, but for what nobody reads here. */
#define ASSET(tag, name, digest) \
    "{\"url\":\"https://api.github.com/x\",\"name\":\"" name "\",\"label\":\"\",\"uploader\":{\"login\":\"x\",\"id\":1}," \
    "\"content_type\":\"application/zip\",\"state\":\"uploaded\",\"size\":543523,\"digest\":\"sha256:" digest "\"," \
    "\"browser_download_url\":\"" PLACE tag "/" name "\"}"
#define RELEASED(tag, assets) \
    "{\"id\":500143005,\"author\":{\"login\":\"x\"},\"tag_name\":\"" tag "\",\"draft\":false,\"prerelease\":true," \
    "\"assets\":[" assets "],\"body\":\"## New\\r\\n\\\"assets\\\": [{ it's \\\\ here ]\"}"
#define BOTH(tag, version) \
    ASSET(tag, "pmshell-" version "-32bit.zip", DIGEST_A) "," ASSET(tag, "pmshell-" version "-64bit.zip", DIGEST_B)

static BOOL Find(const char *pszJson, const WCHAR *pszKind, RELEASE *pr)
{
    return Release_FindNewest(pszJson, (DWORD)lstrlenA(pszJson), pszKind, pr);
}

static void the_newest_release_is_found_for_each_processor(void)
{
    static const char c_szList[] =
        "[" RELEASED("v0.4.0", BOTH("v0.4.0", "0.4.0")) ",\r\n " RELEASED("v0.10.0", BOTH("v0.10.0", "0.10.0")) ","
        RELEASED("v0.9.2", BOTH("v0.9.2", "0.9.2")) "]\n";
    RELEASE release;

    CHECK(Find(c_szList, L"64bit", &release));
    CHECK_STR(release.szVersion, L"0.10.0");
    CHECK_STR(release.szUrl, L"https://github.com/tgeczy/pmshell/releases/download/v0.10.0/pmshell-0.10.0-64bit.zip");
    CHECK_STR(release.szDigest, L"" DIGEST_B);
    CHECK_INT(release.cbZip, 543523);

    CHECK(Find(c_szList, L"32bit", &release));
    CHECK_STR(release.szUrl, L"https://github.com/tgeczy/pmshell/releases/download/v0.10.0/pmshell-0.10.0-32bit.zip");
    CHECK_STR(release.szDigest, L"" DIGEST_A);

    /* These came later, and no older release has one. */
    CHECK(!Find(c_szList, L"arm64", &release));
    CHECK(Find("[" RELEASED("v0.6.0", BOTH("v0.6.0", "0.6.0") "," ASSET("v0.6.0", "pmshell-0.6.0-arm64.zip", DIGEST_A)) "]", L"arm64", &release));
    CHECK_STR(release.szUrl, L"https://github.com/tgeczy/pmshell/releases/download/v0.6.0/pmshell-0.6.0-arm64.zip");
}

/* A release is published first and gets its files after, and one may be for other computers. */
static void a_release_without_our_zip_is_passed_over(void)
{
    RELEASE release;

    CHECK(Find("[" RELEASED("v0.7.0", "") "," RELEASED("v0.6.0", ASSET("v0.6.0", "pmshell-0.6.0-32bit.zip", DIGEST_A) ","
        ASSET("v0.6.0", "pmshell-0.6.0-arm64.zip", DIGEST_A) "," ASSET("v0.6.0", "source-0.6.0-64bit.zip", DIGEST_A) ","
        ASSET("v0.6.0", "pmshell-0.6-64bit.zip", DIGEST_A) "," ASSET("v0.6.0", "pmshell-0.6.0-64bit.zip.txt", DIGEST_A)) ","
        RELEASED("v0.5.0", BOTH("v0.5.0", "0.5.0")) "]", L"64bit", &release));
    CHECK_STR(release.szVersion, L"0.5.0");
}

/* The tag may have moved; the zip says what is in it. */
static void the_version_is_that_of_the_zip_and_not_of_the_tag(void)
{
    RELEASE release;

    CHECK(Find("[" RELEASED("v0.9.0", BOTH("v0.9.0", "0.5.0")) "]", L"64bit", &release));
    CHECK_STR(release.szVersion, L"0.5.0");
}

static void a_file_from_somewhere_else_is_not_taken(void)
{
    RELEASE release;

    CHECK(!Find("[{\"assets\":[{\"name\":\"pmshell-0.9.0-64bit.zip\",\"size\":5,"
        "\"browser_download_url\":\"https://example.com/pmshell-0.9.0-64bit.zip\"}]}]", L"64bit", &release));
    CHECK(!Find("[{\"draft\":true,\"assets\":[" BOTH("v0.9.0", "0.9.0") "]}]", L"64bit", &release));
    CHECK(!Find("[{\"assets\":[{\"name\":\"pmshell-0.9.0-64bit.zip\",\"size\":5,\"state\":\"starter\","
        "\"browser_download_url\":\"" PLACE "v0.9.0/pmshell-0.9.0-64bit.zip\"}]}]", L"64bit", &release));
}

/* GitHub may stop giving it. The update must go on without. */
static void a_zip_without_a_digest_is_still_found(void)
{
    RELEASE release;

    CHECK(Find("[{\"assets\":[{\"name\":\"pmshell-0.9.0-64bit.zip\",\"size\":5,\"digest\":null,"
        "\"browser_download_url\":\"" PLACE "v0.9.0/pmshell-0.9.0-64bit.zip\"}]}]", L"64bit", &release));
    CHECK_STR(release.szDigest, L"");
}

static void an_answer_that_is_no_list_of_releases_finds_nothing(void)
{
    static const char c_szList[] = "[" RELEASED("v0.4.0", BOTH("v0.4.0", "0.4.0")) "]";
    RELEASE release;
    DWORD cb;

    CHECK(!Find("", L"64bit", &release));
    CHECK(!Find("[]", L"64bit", &release));
    CHECK(!Find("<html>Sign in to the hotel network</html>", L"64bit", &release));
    CHECK(!Find("{\"message\":\"API rate limit exceeded\"}", L"64bit", &release));

    /* Cut short anywhere. */
    for (cb = 0; cb < sizeof(c_szList) - 1; cb++)
    {
        char *pch = Mem_Alloc(cb + 1);

        CopyMemory(pch, c_szList, cb);
        if (Release_FindNewest(pch, cb, L"64bit", &release))
            break;
        Mem_Free(pch);
    }
    CHECK_INT(cb, sizeof(c_szList) - 1);
}

static void versions_are_compared_as_numbers(void)
{
    CHECK(Release_ParseVersion(L"0.10.0", L"") > Release_ParseVersion(L"0.9.9", L""));
    CHECK(Release_ParseVersion(L"1.0.0", L"") > Release_ParseVersion(L"0.99.99", L""));
    CHECK(Release_ParseVersion(L"0.5.1", L"") > Release_ParseVersion(L"0.5.0", L""));
    CHECK_INT(Release_ParseVersion(L"0.5", L""), 0);
    CHECK_INT(Release_ParseVersion(L"0.5.0b", L""), 0);
    CHECK_INT(Release_ParseVersion(L"0..5", L""), 0);
    CHECK_INT(Release_ParseVersion(L"0.5.5000000000", L""), 0);
    CHECK_INT(Release_ParseVersion(L"", L""), 0);
}

static void only_what_is_newer_or_was_replaced_is_news(void)
{
    RELEASE release;
    DWORD dwFive = Release_ParseVersion(L"0.5.0", L"");

    CHECK(Find("[" RELEASED("v0.5.0", BOTH("v0.5.0", "0.5.0")) "]", L"64bit", &release));
    CHECK(Release_IsNews(&release, Release_ParseVersion(L"0.4.0", L""), L""));
    CHECK(!Release_IsNews(&release, Release_ParseVersion(L"0.6.0", L""), L"" DIGEST_A));

    /* The same one: only who knows which zip theirs came from can tell. */
    CHECK(!Release_IsNews(&release, dwFive, L""));
    CHECK(!Release_IsNews(&release, dwFive, L"" DIGEST_B));
    CHECK(Release_IsNews(&release, dwFive, L"" DIGEST_A));
    release.szDigest[0] = L'\0';
    CHECK(!Release_IsNews(&release, dwFive, L"" DIGEST_A));
}

/* ---- JSON ---- */

static void a_string_in_json_is_read_with_all_it_can_hold(void)
{
    static const char c_szJson[] = "{ \"plain\":\"abcde\", \"other\" : {\"text\":\"no\"} , \"text\" : \"a\\\"b\\\\c\\/d\\n\\u00e9\xc3\xa9\" , \"n\":12, \"bad\":\"\\u00\"}";
    WCHAR szText[32];
    DWORD dw;
    JSON js;

    CHECK(Json_Open(c_szJson, sizeof(c_szJson) - 1, &js));
    CHECK(Json_GetString(&js, "text", szText, ARRAYSIZE(szText)));
    CHECK_STR(szText, L"a\"b\\c/d\n\x00e9\x00e9");
    CHECK(!Json_GetString(&js, "text", szText, 5));
    CHECK(Json_GetString(&js, "plain", szText, 6));
    CHECK_STR(szText, L"abcde");
    CHECK(!Json_GetString(&js, "plain", szText, 5));
    CHECK_STR(szText, L"");
    CHECK(!Json_GetString(&js, "bad", szText, ARRAYSIZE(szText)));
    CHECK(!Json_GetString(&js, "n", szText, ARRAYSIZE(szText)));
    CHECK(Json_GetNumber(&js, "n", &dw));
    CHECK_INT(dw, 12);
    CHECK(!Json_GetNumber(&js, "text", &dw));
    CHECK(!Json_GetNumber(&js, "none", &dw));
}

/* ---- The checksum ---- */

/* The first two are the examples of the standard; the others end where the length just fits, and just does not. */
static void the_checksum_is_that_of_the_standard(void)
{
    WCHAR szSum[SHA256_CCH];
    BYTE ab[120];

    Sha256_Get((const BYTE *)"abc", 3, szSum);
    CHECK_STR(szSum, L"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    Sha256_Get((const BYTE *)"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, szSum);
    CHECK_STR(szSum, L"248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    Sha256_Get(ab, 0, szSum);
    CHECK_STR(szSum, L"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    FillMemory(ab, sizeof(ab), 'a');
    Sha256_Get(ab, 55, szSum);
    CHECK_STR(szSum, L"9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318");
    Sha256_Get(ab, 119, szSum);
    CHECK_STR(szSum, L"31eba51c313a5c08226adf18d4a359cfdfd8d2e816b13f4af952f7ea6584dcfb");
    Sha256_Get(ab, 120, szSum);
    CHECK_STR(szSum, L"2f3d335432c70b580af0e8e1b3674a7c020d683aa5f73aaaedfdc55af904c21c");
}

/* ---- The zip ---- */

/* A folder, and three files: one packed with codes of its own, one with the fixed ones, one as it is. */
static const BYTE c_abZip[] = {
    0x50, 0x4b, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x9b, 0x5b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x50, 0x4d, 0x53, 0x68, 0x65, 0x6c, 0x6c, 0x2f, 0x50, 0x4b,
    0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x9b, 0x5b, 0x42, 0x1c, 0x7a, 0xa7, 0xbb, 0x02, 0x00, 0x00,
    0xd2, 0x05, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x50, 0x4d, 0x53, 0x68, 0x65, 0x6c, 0x6c, 0x2f, 0x63, 0x6f, 0x75, 0x6e,
    0x74, 0x2e, 0x74, 0x78, 0x74, 0x1d, 0xd4, 0xc1, 0x81, 0xc3, 0x30, 0x0c, 0x03, 0xc1, 0x56, 0x50, 0x82, 0x01, 0x48, 0xb2,
    0xd5, 0x7f, 0x63, 0x59, 0xe6, 0xcf, 0xbb, 0x24, 0x3b, 0x14, 0x1f, 0x59, 0x51, 0xb5, 0xb4, 0x75, 0xf4, 0xea, 0xd3, 0x95,
    0x1f, 0xd9, 0x72, 0xe4, 0xca, 0x4b, 0xde, 0xf2, 0x91, 0x5f, 0xf9, 0x93, 0xaf, 0xf2, 0x28, 0xfc, 0x4d, 0x94, 0x2a, 0x4b,
    0xd9, 0xca, 0x51, 0x5e, 0xe5, 0x53, 0xae, 0xfa, 0xa8, 0x56, 0xf9, 0x97, 0x55, 0x97, 0xba, 0xd5, 0xa3, 0xbe, 0xea, 0xa7,
    0x5e, 0xad, 0x47, 0xcb, 0x5a, 0xd1, 0xe2, 0x13, 0x97, 0xd6, 0xd6, 0x3a, 0x5a, 0xaf, 0xd6, 0xa7, 0x75, 0xb5, 0x1f, 0x6d,
    0x6b, 0x47, 0xbb, 0xda, 0x7c, 0xa1, 0xad, 0x7d, 0xb4, 0x5f, 0xed, 0x4f, 0xfb, 0xea, 0x3c, 0x3a, 0xd6, 0x89, 0x4e, 0x75,
    0x96, 0x0e, 0xdf, 0xf7, 0xe8, 0xbc, 0x3a, 0x9f, 0xce, 0xd5, 0xfb, 0xe8, 0xb5, 0xde, 0xe8, 0xad, 0xde, 0xa5, 0x77, 0xeb,
    0xe5, 0xe7, 0xbc, 0x7a, 0x3f, 0xbd, 0x57, 0xdf, 0xa3, 0xcf, 0xfa, 0xa2, 0xaf, 0xfa, 0x96, 0xbe, 0xad, 0xef, 0xe8, 0xe3,
    0xd7, 0x7e, 0xfa, 0xae, 0xee, 0xa3, 0x6b, 0xdd, 0xe8, 0x56, 0x77, 0xe9, 0x6e, 0xdd, 0xa3, 0xfb, 0xea, 0x12, 0x63, 0x6a,
    0x90, 0xe3, 0xa1, 0xc7, 0x43, 0x90, 0x87, 0x22, 0x0f, 0x49, 0x1e, 0x9a, 0x3c, 0x44, 0x79, 0xa8, 0xf2, 0x90, 0xe5, 0x61,
    0xee, 0x9f, 0x8d, 0xb9, 0x09, 0x37, 0xe5, 0x26, 0xdd, 0xb4, 0x9b, 0x78, 0x53, 0x6f, 0xf2, 0xd1, 0xcf, 0x04, 0x74, 0xa6,
    0x2f, 0x73, 0x34, 0x34, 0x11, 0x4d, 0x45, 0x93, 0xd1, 0x74, 0x34, 0x21, 0x4d, 0x49, 0x93, 0xd2, 0xb4, 0x74, 0x07, 0x82,
    0x39, 0x72, 0x9a, 0x9e, 0x26, 0xa8, 0x29, 0x6a, 0x92, 0x9a, 0xa6, 0x26, 0xaa, 0xa9, 0x6a, 0xb2, 0x7a, 0x8d, 0x18, 0x73,
    0x94, 0x35, 0x69, 0x4d, 0x5b, 0x13, 0xd7, 0xd4, 0x35, 0x79, 0x4d, 0x5f, 0x13, 0xd8, 0x14, 0xf6, 0x1e, 0x5a, 0xe6, 0x88,
    0x6c, 0x2a, 0x9b, 0xcc, 0xa6, 0xb3, 0x09, 0x6d, 0x4a, 0x9b, 0xd4, 0xa6, 0xb5, 0x89, 0xed, 0x33, 0x3b, 0xc0, 0x1c, 0xbd,
    0x4d, 0x70, 0x53, 0xdc, 0x24, 0x37, 0xcd, 0x4d, 0x74, 0x53, 0xdd, 0x64, 0x37, 0xdd, 0xfd, 0xce, 0xb2, 0x30, 0x47, 0x7a,
    0xd3, 0xde, 0xc4, 0x37, 0xf5, 0x4d, 0x7e, 0xd3, 0xdf, 0x00, 0x18, 0x01, 0x43, 0xe0, 0x6f, 0xb6, 0x8a, 0x39, 0x14, 0x0c,
    0x83, 0x71, 0x30, 0x10, 0x46, 0xc2, 0x50, 0x18, 0x0b, 0x83, 0x61, 0x34, 0x7c, 0x67, 0xfd, 0x66, 0xff, 0x58, 0x40, 0x3c,
    0x82, 0x47, 0xf0, 0x08, 0x1e, 0xc1, 0x23, 0x78, 0x04, 0x8f, 0xe0, 0x11, 0x3c, 0xe2, 0x59, 0x54, 0xe6, 0xf0, 0x08, 0x1e,
    0xc1, 0x23, 0x78, 0x04, 0x8f, 0xe0, 0x11, 0x3c, 0x32, 0xfb, 0x3c, 0x0b, 0xfd, 0xdf, 0x68, 0xe6, 0x66, 0xa7, 0x67, 0xa9,
    0x67, 0xab, 0x67, 0xad, 0x67, 0xaf, 0x67, 0xb1, 0xf1, 0x08, 0x1e, 0xc1, 0x23, 0x9d, 0xd5, 0x67, 0x0e, 0x8f, 0xe0, 0x11,
    0x3c, 0x82, 0x47, 0xf0, 0x08, 0x1e, 0xc1, 0x23, 0x78, 0x04, 0x8f, 0xac, 0x79, 0x23, 0xcc, 0xe1, 0x11, 0x3c, 0x82, 0x47,
    0xf0, 0x08, 0x1e, 0xc1, 0x23, 0x78, 0x04, 0x8f, 0xe0, 0x91, 0x3d, 0x8f, 0x89, 0x39, 0x3c, 0x82, 0x47, 0xf0, 0x08, 0x1e,
    0xc1, 0x23, 0x78, 0x04, 0x8f, 0xe0, 0x11, 0x3c, 0x72, 0xe6, 0xd5, 0x31, 0x87, 0x47, 0xf0, 0x08, 0x1e, 0xc1, 0x23, 0x78,
    0x04, 0x8f, 0xe0, 0x11, 0x3c, 0x82, 0x47, 0xde, 0x79, 0x9e, 0xcc, 0xe1, 0x11, 0x3c, 0x82, 0x47, 0xf0, 0x08, 0x1e, 0xc1,
    0x23, 0x78, 0x04, 0x8f, 0xe0, 0x91, 0x6f, 0xde, 0x31, 0x73, 0x78, 0x04, 0x8f, 0xe0, 0x11, 0x3c, 0x82, 0x47, 0xf0, 0x08,
    0x1e, 0xc1, 0x23, 0x78, 0xe4, 0xce, 0x83, 0x9f, 0x17, 0xcf, 0x93, 0xc7, 0xa3, 0x78, 0x14, 0x8f, 0xe2, 0x51, 0x3c, 0x8a,
    0x47, 0xf1, 0x28, 0x1e, 0xc5, 0xa3, 0x9e, 0xd3, 0xc0, 0x1c, 0x1e, 0xc5, 0xa3, 0x78, 0x14, 0x8f, 0xe2, 0x51, 0x3c, 0x8a,
    0x47, 0xf1, 0x28, 0x1e, 0xcd, 0xdc, 0x10, 0xe6, 0xf0, 0x28, 0x1e, 0xc5, 0xa3, 0x78, 0x14, 0x8f, 0xe2, 0xd1, 0xb9, 0x34,
    0x73, 0x6a, 0xe6, 0xd6, 0xfc, 0x8f, 0x0d, 0x73, 0x73, 0x6e, 0xe6, 0xde, 0xcc, 0xc1, 0x99, 0x8b, 0x33, 0x27, 0x07, 0x8f,
    0xe2, 0x51, 0x3c, 0x8a, 0x47, 0xd7, 0x5c, 0x25, 0xe6, 0xf0, 0x28, 0x1e, 0xc5, 0xa3, 0x78, 0x14, 0x8f, 0xe2, 0x51, 0x3c,
    0x8a, 0x47, 0xf1, 0xe8, 0x9e, 0xf3, 0xc5, 0x1c, 0x1e, 0xc5, 0xa3, 0x78, 0x14, 0x8f, 0xe2, 0x51, 0x3c, 0x8a, 0x47, 0xf1,
    0x28, 0x1e, 0x3d, 0x73, 0xe7, 0x98, 0xc3, 0xa3, 0x78, 0x14, 0x8f, 0xe2, 0x51, 0x3c, 0x8a, 0x47, 0xf1, 0x28, 0x1e, 0xc5,
    0xa3, 0xef, 0x1c, 0x44, 0xe6, 0xf0, 0x28, 0x1e, 0xc5, 0xa3, 0x78, 0x14, 0x8f, 0xe2, 0x51, 0x3c, 0x8a, 0x47, 0xf1, 0xe8,
    0x37, 0x97, 0x93, 0x39, 0x3c, 0x8a, 0x47, 0xf1, 0x28, 0x1e, 0xc5, 0xa3, 0x78, 0x14, 0x8f, 0xe2, 0x51, 0x3c, 0x7a, 0xe7,
    0xc4, 0x5e, 0xfd, 0x00, 0x50, 0x4b, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x9b, 0x5b, 0xd7, 0x86,
    0x7e, 0x75, 0x11, 0x00, 0x00, 0x00, 0x1d, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x50, 0x4d, 0x53, 0x68, 0x65, 0x6c,
    0x6c, 0x2f, 0x66, 0x69, 0x78, 0x65, 0x64, 0x2e, 0x74, 0x78, 0x74, 0xcb, 0xcf, 0x4b, 0x55, 0x28, 0x29, 0xcf, 0x57, 0xc8,
    0x47, 0xa3, 0x4b, 0x32, 0x8a, 0x52, 0x53, 0x01, 0x50, 0x4b, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x9b, 0x5b, 0xb3, 0x24, 0x4e, 0x96, 0x08, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x12, 0x00, 0x00, 0x00, 0x50, 0x4d,
    0x53, 0x68, 0x65, 0x6c, 0x6c, 0x2f, 0x73, 0x74, 0x6f, 0x72, 0x65, 0x64, 0x2e, 0x74, 0x78, 0x74, 0x61, 0x73, 0x20, 0x69,
    0x74, 0x20, 0x69, 0x73, 0x50, 0x4b, 0x01, 0x02, 0x14, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x9b, 0x5b,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0x4d, 0x53, 0x68, 0x65, 0x6c, 0x6c, 0x2f, 0x50, 0x4b,
    0x01, 0x02, 0x14, 0x00, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x9b, 0x5b, 0x42, 0x1c, 0x7a, 0xa7, 0xbb, 0x02,
    0x00, 0x00, 0xd2, 0x05, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x26, 0x00, 0x00, 0x00, 0x50, 0x4d, 0x53, 0x68, 0x65, 0x6c, 0x6c, 0x2f, 0x63, 0x6f, 0x75, 0x6e, 0x74, 0x2e, 0x74, 0x78,
    0x74, 0x50, 0x4b, 0x01, 0x02, 0x14, 0x00, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x9b, 0x5b, 0xd7, 0x86, 0x7e,
    0x75, 0x11, 0x00, 0x00, 0x00, 0x1d, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x10, 0x03, 0x00, 0x00, 0x50, 0x4d, 0x53, 0x68, 0x65, 0x6c, 0x6c, 0x2f, 0x66, 0x69, 0x78, 0x65, 0x64,
    0x2e, 0x74, 0x78, 0x74, 0x50, 0x4b, 0x01, 0x02, 0x14, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x9b, 0x5b,
    0xb3, 0x24, 0x4e, 0x96, 0x08, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0x03, 0x00, 0x00, 0x50, 0x4d, 0x53, 0x68, 0x65, 0x6c, 0x6c, 0x2f, 0x73, 0x74,
    0x6f, 0x72, 0x65, 0x64, 0x2e, 0x74, 0x78, 0x74, 0x50, 0x4b, 0x05, 0x06, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x04, 0x00,
    0xf4, 0x00, 0x00, 0x00, 0x88, 0x03, 0x00, 0x00, 0x00, 0x00
};

static void every_kind_of_file_comes_out_of_a_zip(void)
{
    static const WCHAR *const c_apszNames[] = { L"PMShell/", L"PMShell/count.txt", L"PMShell/fixed.txt", L"PMShell/stored.txt" };
    char szCount[2048] = "";
    ZIPENTRY entry;
    BYTE *pb;
    UINT i;

    for (i = 0; i < 400; i++)
        wnsprintfA(szCount + lstrlenA(szCount), 8, "%u ", i);

    for (i = 0; i < ARRAYSIZE(c_apszNames); i++)
    {
        CHECK(Unzip_GetEntry(c_abZip, sizeof(c_abZip), i, &entry));
        CHECK_STR(entry.szName, c_apszNames[i]);
        pb = Unzip_GetFile(c_abZip, sizeof(c_abZip), &entry);
        CHECK(pb != NULL);
        if (pb != NULL)     /* there is a zero after each */
            CHECK(lstrcmpA((const char *)pb, i == 0 ? "" : i == 1 ? szCount : i == 2 ? "one two one two one two three" : "as it is") == 0);
        Mem_Free(pb);
    }
    CHECK(!Unzip_GetEntry(c_abZip, sizeof(c_abZip), i, &entry));
}

static UINT CountGood(const BYTE *pbZip, DWORD cbZip)
{
    ZIPENTRY entry;
    UINT cGood = 0;
    UINT i;

    for (i = 0; Unzip_GetEntry(pbZip, cbZip, i, &entry); i++)
    {
        BYTE *pb = Unzip_GetFile(pbZip, cbZip, &entry);

        cGood += pb != NULL && entry.cb > 0;
        Mem_Free(pb);
    }
    return cGood;
}

/* Each byte changed in turn, and the zip cut short at each. It may fail, but not read or write elsewhere. */
static void a_damaged_zip_gives_no_wrong_file(void)
{
    BYTE *pb = Mem_Alloc(sizeof(c_abZip));
    DWORD cb;

    CHECK_INT(CountGood(c_abZip, sizeof(c_abZip)), 3);
    for (cb = 0; cb < sizeof(c_abZip); cb++)
    {
        BYTE *pbShort = Mem_Alloc(cb + 1);

        CopyMemory(pbShort, c_abZip, cb);
        if (CountGood(pbShort, cb) != 0)
            break;
        Mem_Free(pbShort);

        CopyMemory(pb, c_abZip, sizeof(c_abZip));
        pb[cb] ^= 0xFF;
        CountGood(pb, sizeof(c_abZip));
        pb[cb] ^= 0xFE;
        CountGood(pb, sizeof(c_abZip));
    }
    CHECK_INT(cb, sizeof(c_abZip));

    /* The packed bytes of the first file: whatever is made of them, the checksum notices. The last has bits left over. */
    for (cb = 85; cb < 783; cb++)
    {
        CopyMemory(pb, c_abZip, sizeof(c_abZip));
        pb[cb] ^= 0x10;
        if (CountGood(pb, sizeof(c_abZip)) != 2)
            break;
    }
    CHECK_INT(cb, 783);
    Mem_Free(pb);
}

/* ---- Looking and installing ---- */

#define NEW_VERSION "0.99.1"

/* A zip with files as they are, made by the test. */
static BYTE  s_abZip[8192];
static DWORD s_cbZip;
static BYTE  s_abCentral[2048];
static DWORD s_cbCentral;
static WORD  s_cEntries;

static void PutWord(BYTE *pb, UINT ib, DWORD dw)  { pb[ib] = (BYTE)dw; pb[ib + 1] = (BYTE)(dw >> 8); }
static void PutDword(BYTE *pb, UINT ib, DWORD dw) { PutWord(pb, ib, dw); PutWord(pb, ib + 2, dw >> 16); }

static DWORD CrcOf(const BYTE *pb, DWORD cb)
{
    DWORD dwCrc = MAXDWORD;
    int i;

    for (; cb > 0; cb--, pb++)
    {
        dwCrc ^= *pb;
        for (i = 0; i < 8; i++)
            dwCrc = dwCrc >> 1 ^ (dwCrc & 1 ? 0xEDB88320 : 0);
    }
    return ~dwCrc;
}

static void BeginZip(void)
{
    ZeroMemory(s_abZip, sizeof(s_abZip));
    ZeroMemory(s_abCentral, sizeof(s_abCentral));
    s_cbZip = s_cbCentral = s_cEntries = 0;
}

static void AddToZip(const char *pszName, const void *pv, DWORD cb)
{
    BYTE *pbLocal = s_abZip + s_cbZip;
    BYTE *pbCentral = s_abCentral + s_cbCentral;
    DWORD cchName = (DWORD)lstrlenA(pszName);
    DWORD dwCrc = CrcOf(pv, cb);

    PutDword(pbLocal, 0, 0x04034b50);
    PutDword(pbLocal, 14, dwCrc);
    PutDword(pbLocal, 18, cb);
    PutDword(pbLocal, 22, cb);
    PutWord(pbLocal, 26, cchName);
    CopyMemory(pbLocal + 30, pszName, cchName);
    CopyMemory(pbLocal + 30 + cchName, pv, cb);

    PutDword(pbCentral, 0, 0x02014b50);
    PutDword(pbCentral, 16, dwCrc);
    PutDword(pbCentral, 20, cb);
    PutDword(pbCentral, 24, cb);
    PutWord(pbCentral, 28, cchName);
    PutDword(pbCentral, 42, s_cbZip);
    CopyMemory(pbCentral + 46, pszName, cchName);

    s_cbZip += 30 + cchName + cb;
    s_cbCentral += 46 + cchName;
    s_cEntries++;
}

static void EndZip(void)
{
    BYTE *pb = s_abZip + s_cbZip + s_cbCentral;

    CopyMemory(s_abZip + s_cbZip, s_abCentral, s_cbCentral);
    PutDword(pb, 0, 0x06054b50);
    PutWord(pb, 10, s_cEntries);
    PutDword(pb, 12, s_cbCentral);
    PutDword(pb, 16, s_cbZip);
    s_cbZip += s_cbCentral + 22;
}

/* As much of a program as is looked at. */
static void AddProgram(const char *pszName, WORD wMachine, DWORD dwMinor)
{
    static struct {
        IMAGE_DOS_HEADER dos;
        IMAGE_NT_HEADERS nt;
        VS_FIXEDFILEINFO vi;
    } s_program;

    ZeroMemory(&s_program, sizeof(s_program));
    s_program.dos.e_magic = IMAGE_DOS_SIGNATURE;
    s_program.dos.e_lfanew = (LONG)((BYTE *)&s_program.nt - (BYTE *)&s_program);
    s_program.nt.Signature = IMAGE_NT_SIGNATURE;
    s_program.nt.FileHeader.Machine = wMachine;
    s_program.vi.dwSignature = 0xFEEF04BD;
    s_program.vi.dwStrucVersion = 0x00010000;
    s_program.vi.dwFileVersionMS = dwMinor;
    s_program.vi.dwFileVersionLS = 1 << 16;
    AddToZip(pszName, &s_program, sizeof(s_program));
}

#define OTHER_MACHINE   (sizeof(void *) == 8 ? IMAGE_FILE_MACHINE_I386 : IMAGE_FILE_MACHINE_AMD64)

static void MakeGoodZip(void)
{
    BeginZip();
    AddToZip("PMShell/", "", 0);
    AddToZip("PMShell/README.md", "new", 3);
    AddToZip("PMShell/added.txt", "new", 3);
    AddToZip("PMShell/../evil.txt", "new", 3);
    AddToZip("evil.txt", "new", 3);
    AddProgram("PMShell/pmshell.exe", RELEASE_MACHINE, 99);
    AddProgram("PMShell/winfile.exe", RELEASE_MACHINE, 4);
    EndZip();
}

static void PutFile(const WCHAR *pszFile, const char *pszText)
{
    HANDLE hFile = CreateFileW(Fixture_Path(pszFile), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD cb;

    CHECK(hFile != INVALID_HANDLE_VALUE);
    WriteFile(hFile, pszText, (DWORD)lstrlenA(pszText), &cb, NULL);
    CloseHandle(hFile);
}

static BOOL Holds(const WCHAR *pszFile, const char *pszText)
{
    char szText[16] = "";
    DWORD cb = 0;
    HANDLE hFile = CreateFileW(Fixture_Path(pszFile), GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL);

    if (hFile == INVALID_HANDLE_VALUE)
        return FALSE;
    ReadFile(hFile, szText, sizeof(szText) - 1, &cb, NULL);
    CloseHandle(hFile);
    return lstrcmpA(szText, pszText) == 0;
}

static BOOL IsThere(const WCHAR *pszFile)
{
    return GetFileAttributesW(Fixture_Path(pszFile)) != INVALID_FILE_ATTRIBUTES;
}

static BOOL MoveOne(const WCHAR *pszFrom, const WCHAR *pszTo)
{
    WCHAR szFrom[MAX_PATH];

    lstrcpynW(szFrom, Fixture_Path(pszFrom), MAX_PATH);
    return MoveFileW(szFrom, Fixture_Path(pszTo));
}

static char s_szList[2048];

/* What GitHub says: a release with this version, and the zip made last. */
static void SayReleased(const char *pszVersion)
{
    WCHAR szDigest[SHA256_CCH];

    Sha256_Get(s_abZip, s_cbZip, szDigest);
    wsprintfA(s_szList, "[{\"tag_name\":\"v%s\",\"assets\":[{\"name\":\"pmshell-%s-%ls.zip\",\"size\":%u,\"digest\":\"sha256:%ls\","
        "\"browser_download_url\":\"" PLACE "v%s/pmshell-%s-%ls.zip\"}]}]",
        pszVersion, pszVersion, RELEASE_KIND, (UINT)s_cbZip, szDigest, pszVersion, pszVersion, RELEASE_KIND);
    g_outside.pszWebList = s_szList;
    g_outside.pbWebZip = s_abZip;
    g_outside.cbWebZip = s_cbZip;
}

/* PMShell as it was installed, in the folder of the tests, and a new one on the web. */
static void Prepare(void)
{
    Fixture_Reset();
    Install_ForgetPrevious();
    CreateDirectoryW(Fixture_Path(L"program"), NULL);
    PutFile(L"program\\pmshell.exe", "old");
    PutFile(L"program\\winfile.exe", "old");
    PutFile(L"program\\README.md", "old");
    PutFile(L"program\\mine.txt", "mine");
    DeleteFileW(Fixture_Path(L"program\\added.txt"));
    Install_SetFolder(Fixture_Path(L"program"));
    Settings_SetInstalled(L"0.0.0", L"");
    Settings_SetLastLook(0);
    MakeGoodZip();
    SayReleased(NEW_VERSION);
}

/* Nothing may be made, changed or removed in it, as in C:\\Windows without the rights. */
static void LockOwnFolder(BOOL fLock)
{
    PSECURITY_DESCRIPTOR psd = NULL;

    CHECK(ConvertStringSecurityDescriptorToSecurityDescriptorW(
        fLock ? L"D:P(D;OICI;DCLCSDDT;;;WD)(A;OICI;FA;;;WD)" : L"D:P(A;OICI;FA;;;WD)", SDDL_REVISION_1, &psd, NULL));
    CHECK(SetFileSecurityW(Fixture_Path(L"program"), DACL_SECURITY_INFORMATION, psd));
    LocalFree(psd);
}

static BOOL IsAsBefore(void)
{
    return Holds(L"program\\pmshell.exe", "old") && Holds(L"program\\winfile.exe", "old") &&
        Holds(L"program\\README.md", "old") && Holds(L"program\\mine.txt", "mine") && !IsThere(L"program\\added.txt") &&
        !IsThere(L"program\\pmshell-new") && !IsThere(L"program\\pmshell-previous");
}

static BOOL IsNew(void)
{
    return !Holds(L"program\\pmshell.exe", "old") && !Holds(L"program\\winfile.exe", "old") && IsThere(L"program\\winfile.exe") &&
        Holds(L"program\\README.md", "new") && Holds(L"program\\added.txt", "new") && Holds(L"program\\mine.txt", "mine") &&
        !IsThere(L"program\\pmshell-new") && Holds(L"program\\pmshell-previous\\pmshell.exe", "old");
}

static void who_says_yes_gets_the_new_version(void)
{
    WCHAR szDigest[SHA256_CCH], szInstalled[SHA256_CCH];

    Prepare();
    g_outside.nAnswer = IDYES;
    CHECK(Update_Ask(g_hwndFrame, NULL));
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"" NEW_VERSION) != NULL);
    CHECK(IsNew());
    CHECK(!IsThere(L"evil.txt") && !IsThere(L"program\\evil.txt"));

    Sha256_Get(s_abZip, s_cbZip, szDigest);
    Settings_GetInstalled(L"" NEW_VERSION, szInstalled, ARRAYSIZE(szInstalled));
    CHECK_STR(szInstalled, szDigest);
    Settings_GetInstalled(L"0.99.2", szInstalled, ARRAYSIZE(szInstalled));
    CHECK_STR(szInstalled, L"");

    /* The one before is let go only by the new one, not by this one that is still here. */
    g_settings.nUpdateHours = 0;
    SendMessageW(g_hwndFrame, WM_TIMER, 43, 0);
    CHECK(Install_HasPrevious());
    Install_ForgetPrevious();
    CHECK(!IsThere(L"program\\pmshell-previous"));
}

/* What the one with the rights does, in a program of its own. */
static void InstallAsAdmin(void)
{
    LockOwnFolder(FALSE);
    CHECK_INT(Update_InstallNow(), 0);
    LockOwnFolder(TRUE);
}

static void GoBackAsAdmin(void)
{
    LockOwnFolder(FALSE);
    CHECK(Install_GoBack());
}

static void where_only_an_administrator_may_write_windows_is_asked(void)
{
    Prepare();
    LockOwnFolder(TRUE);
    CHECK(Install_NeedsAdmin());
    g_outside.nRightsLess = 1;
    g_outside.nAnswer = IDYES;

    /* No is no, and needs no word. */
    g_outside.fAdminRefused = TRUE;
    CHECK(!Update_Ask(g_hwndFrame, NULL));
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(IsAsBefore());

    g_outside.fAdminRefused = FALSE;
    g_outside.nAnswer = IDYES;
    g_outside.pfnAsAdmin = InstallAsAdmin;
    CHECK(Update_Ask(g_hwndFrame, NULL));
    CHECK_STR(g_outside.szAsAdmin, L"/update");
    CHECK_INT(g_outside.cMessages, 2);
    CHECK(IsNew());
    CHECK(Install_IsDone());

    /* The new one is no good, and the way back takes the same rights. */
    g_outside.pfnAsAdmin = GoBackAsAdmin;
    CHECK(Update_GoBack());
    CHECK_STR(g_outside.szAsAdmin, L"/goback");
    CHECK(IsAsBefore());
    LockOwnFolder(FALSE);
}

static void who_says_no_keeps_what_they_have(void)
{
    Prepare();
    g_outside.nAnswer = IDNO;
    CHECK(!Update_Ask(g_hwndFrame, NULL));
    CHECK_INT(g_outside.cWebAsked, 1);
    CHECK(IsAsBefore());
}

/* A release with these notes, in JSON. */
#define NOTED(version, body) \
    "{\"tag_name\":\"v" version "\",\"assets\":[" BOTH("v" version, version) "],\"body\":\"" body "\"}"

static void what_is_new_is_read_from_the_notes_of_all_later_releases(void)
{
    static const char c_szList[] =
        "[" NOTED("0.9.2", "# PMShell\\n**Hi**\\n## In short \\n\\n- One\\n- Two \\u00e9\\n\\n## In detail\\n- Three") ","
        NOTED("0.9.1", "Nothing in short\\r\\n## In shorts\\r\\nno") ","
        NOTED("0.9.0", "## in short\\r\\nFour\\r\\n\\r\\nFive") "," NOTED("0.8.0", "## In short\\nOld") "]";
    WCHAR szNews[256], szCut[12];

    Release_GetNews(c_szList, sizeof(c_szList) - 1, L"64bit", RELEASE_VERSION(0, 8, 0), szNews, ARRAYSIZE(szNews));
    CHECK_STR(szNews, L"PMShell 0.9.2\n- One\n- Two \x00e9\n\nPMShell 0.9.0\nFour\r\n\r\nFive");
    Release_GetNews(c_szList, sizeof(c_szList) - 1, L"64bit", RELEASE_VERSION(0, 9, 2), szNews, ARRAYSIZE(szNews));
    CHECK_STR(szNews, L"");
    Release_GetNews(c_szList, sizeof(c_szList) - 1, L"64bit", 1, szCut, ARRAYSIZE(szCut));
    CHECK(lstrlenW(szCut) < (int)ARRAYSIZE(szCut));
    Release_GetNews(c_szList, 200, L"64bit", 1, szNews, ARRAYSIZE(szNews));
    CHECK_STR(szNews, L"");
}

/* The news come first, from their beginning and with nothing selected; the Enter of before is no yes. */
static void ReadNews(HWND hwndDlg)
{
    DWORD dwFrom = 1, dwTo = 1;
    WCHAR szText[512];

    CHECK_INT(GetDlgCtrlID(GetFocus()), IDC_TEXTFIELD);
    SendDlgItemMessageW(hwndDlg, IDC_TEXTFIELD, EM_GETSEL, (WPARAM)&dwFrom, (LPARAM)&dwTo);
    CHECK(dwFrom == 0 && dwTo == 0);
    GetDlgItemTextW(hwndDlg, IDC_TEXTFIELD, szText, ARRAYSIZE(szText));
    CHECK_STR(szText, L"PMShell " NEW_VERSION L"\r\n- Faster");
    GetDlgItemTextW(hwndDlg, IDC_TEXTABOVE, szText, ARRAYSIZE(szText));
    CHECK(StrStrW(szText, L"" NEW_VERSION) != NULL);
    CHECK_INT(LOWORD(SendMessageW(hwndDlg, DM_GETDEFID, 0, 0)), IDNO);
}

/* Before it comes the one that says it is looking, and goes by itself. */
static BOOL IsWaiting(HWND hwndDlg, void (*pfnInDialog)(HWND hwndDlg))
{
    if (GetDlgItem(hwndDlg, IDC_TEXTFIELD) != NULL)
        return FALSE;

    OnNextDialog(pfnInDialog);
    return TRUE;
}

static void ReadAndRefuse(HWND hwndDlg)
{
    if (IsWaiting(hwndDlg, ReadAndRefuse))
        return;

    ReadNews(hwndDlg);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void ReadAndAgree(HWND hwndDlg)
{
    if (IsWaiting(hwndDlg, ReadAndAgree))
        return;

    ReadNews(hwndDlg);
    Dialog_Press(hwndDlg, IDYES);
}

static void who_is_asked_can_read_what_is_new(void)
{
    static const char c_szNotes[] = ",\"body\":\"## In short\\n- Faster\"}]";

    Prepare();
    lstrcpyA(s_szList + lstrlenA(s_szList) - 2, c_szNotes);

    OnNextDialog(ReadAndRefuse);
    CHECK(!Update_Ask(g_hwndFrame, NULL));
    CHECK(DialogCameUp());
    CHECK(IsAsBefore());

    OnNextDialog(ReadAndAgree);
    CHECK(Update_Ask(g_hwndFrame, NULL));
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cMessages, 0);
    CHECK(IsNew());
    Install_ForgetPrevious();
}

static void who_has_the_newest_is_told_so(void)
{
    Prepare();
    SayReleased("0.1.0");
    CHECK(!Update_Ask(g_hwndFrame, NULL));
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"newest") != NULL);
    CHECK(IsAsBefore());
}

static void CheckRefused(const WCHAR *pszWhy)
{
    g_outside.nAnswer = IDYES;
    CHECK(!Update_Ask(g_hwndFrame, NULL));
    CHECK(StrStrW(g_outside.szMessage, pszWhy) != NULL);
    CHECK(IsAsBefore());
}

static void a_zip_that_is_not_right_changes_nothing(void)
{
    /* Not the one that GitHub described. */
    Prepare();
    s_abZip[60] ^= 1;
    CheckRefused(L"did not arrive");

    /* For the other kind of Windows. */
    Prepare();
    BeginZip();
    AddProgram("PMShell/pmshell.exe", RELEASE_MACHINE, 99);
    AddProgram("PMShell/winfile.exe", OTHER_MACHINE, 4);
    EndZip();
    SayReleased(NEW_VERSION);
    CheckRefused(L"did not arrive");

    /* Another version than its name says, which would be offered for ever. */
    Prepare();
    BeginZip();
    AddProgram("PMShell/pmshell.exe", RELEASE_MACHINE, 98);
    AddProgram("PMShell/winfile.exe", RELEASE_MACHINE, 4);
    EndZip();
    SayReleased(NEW_VERSION);
    CheckRefused(L"did not arrive");

    /* The list of what is in it breaks off after the two programs. */
    Prepare();
    BeginZip();
    AddProgram("PMShell/pmshell.exe", RELEASE_MACHINE, 99);
    AddProgram("PMShell/winfile.exe", RELEASE_MACHINE, 4);
    s_cEntries++;
    EndZip();
    SayReleased(NEW_VERSION);
    CheckRefused(L"did not arrive");

    /* Without File Manager. */
    Prepare();
    BeginZip();
    AddProgram("PMShell/pmshell.exe", RELEASE_MACHINE, 99);
    EndZip();
    SayReleased(NEW_VERSION);
    CheckRefused(L"did not arrive");
}

static void a_file_that_is_in_use_changes_nothing(void)
{
    HANDLE hFile;

    Prepare();
    hFile = CreateFileW(Fixture_Path(L"program\\winfile.exe"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(hFile != INVALID_HANDLE_VALUE);
    CheckRefused(L"winfile.exe");
    CloseHandle(hFile);
}

static void without_a_connection_who_asked_is_told(void)
{
    Prepare();
    g_outside.dwWebError = 12007;
    CHECK(!Update_Ask(g_hwndFrame, NULL));
    CHECK(StrStrW(g_outside.szMessage, L"12007") != NULL);
    CHECK_INT(Settings_GetLastLook(), 0);
}

/* 43 is the timer of update.c. The first tick may begin a search, and one after its end collects what it found. */
static void Tick(void)
{
    int cAsked = g_outside.cWebAsked;
    int i;

    SendMessageW(g_hwndFrame, WM_TIMER, 43, 0);
    for (i = 0; i < 10 && g_outside.cWebAsked == cAsked; i++)
        Sleep(10);
    if (g_outside.cWebAsked != cAsked)
    {
        Sleep(50);
        SendMessageW(g_hwndFrame, WM_TIMER, 43, 0);
    }
    Pump();
}

static void by_itself_it_looks_every_so_many_hours_and_tells_in_a_balloon(void)
{
    const NOTE *pn;
    int nHour;

    Prepare();
    Notify_Stop();
    g_settings.nUpdateHours = 24;
    Tick();
    CHECK_INT(g_outside.cWebAsked, 1);
    CHECK_INT(g_outside.cMessages, 0);
    pn = Notify_Get(0);
    CHECK(pn != NULL && StrStrW(pn->szText, L"" NEW_VERSION) != NULL);
    CHECK(IsAsBefore());
    nHour = Settings_GetLastLook();
    CHECK(nHour > 3700000 && nHour < 5000000);     /* hours since 1601, in this century */

    /* A click asks, and installs nothing by itself. */
    g_outside.nAnswer = IDNO;
    if (pn != NULL)
        Notify_Click(pn->idNote);
    Pump();
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(g_outside.cWebAsked, 2);

    /* Not again before its time, nor when it is turned off. */
    Tick();
    CHECK_INT(g_outside.cWebAsked, 2);
    Settings_SetLastLook(nHour - 24);
    g_settings.nUpdateHours = 0;
    Tick();
    CHECK_INT(g_outside.cWebAsked, 2);
    g_settings.nUpdateHours = 24;
    Tick();
    CHECK_INT(g_outside.cWebAsked, 3);

    /* The clock was wrong the last time. */
    Settings_SetLastLook(nHour + 1000);
    Tick();
    CHECK_INT(g_outside.cWebAsked, 4);
    Notify_Stop();
}

static void by_itself_it_does_not_say_that_it_could_not_look(void)
{
    const NOTE *pn = Notify_Get(0);
    DWORD idBefore = pn != NULL ? pn->idNote : 0;

    Prepare();
    g_settings.nUpdateHours = 24;
    g_outside.dwWebError = 12007;
    Tick();
    CHECK_INT(g_outside.cWebAsked, 1);
    CHECK_INT(g_outside.cMessages, 0);
    pn = Notify_Get(0);
    CHECK_INT(pn != NULL ? pn->idNote : 0, idBefore);

    /* The next time it tries again. */
    CHECK_INT(Settings_GetLastLook(), 0);
    Tick();
    CHECK_INT(g_outside.cWebAsked, 2);
}

static void a_new_version_that_does_not_start_makes_way_for_the_old_one(void)
{
    Prepare();
    g_outside.nAnswer = IDYES;
    g_outside.fIsShell = TRUE;
    CHECK(Logon_SetShell());
    CHECK(Update_Ask(g_hwndFrame, NULL));
    g_outside.fNewFails = TRUE;
    Shell_WantRestart();
    CHECK(Shell_RestartIfWanted());
    CHECK_INT(g_outside.cNewStarted, 1);
    CHECK_INT(g_outside.cStarted, 1);
    CHECK(StrStrIW(g_outside.szStarted, L"explorer") == NULL);
    CHECK(IsAsBefore());
    CHECK(StrStrW(g_outside.szMessage, L"did not start") != NULL);

    /* While nobody knew how it would end the next sign-in was Explorer's. Now it is PMShell's again. */
    CHECK(g_outside.fNewChosen);
    CHECK(!g_outside.fChosenMeanwhile);
    CHECK(Logon_GetChoice() == LOGON_SHELL);

    /* The next restart is one like any other. */
    Shell_WantRestart();
    CHECK(Shell_RestartIfWanted());
    CHECK_INT(g_outside.cNewStarted, 1);
}

/* A File Manager that has been open since the update before the last one holds its file there. */
static void an_old_file_that_is_still_held_is_not_taken_for_the_last_one(void)
{
    HANDLE hFile;

    Prepare();
    CreateDirectoryW(Fixture_Path(L"program\\pmshell-previous"), NULL);
    PutFile(L"program\\pmshell-previous\\winfile.exe", "older");
    hFile = CreateFileW(Fixture_Path(L"program\\pmshell-previous\\winfile.exe"), GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, 0, NULL);
    g_outside.nAnswer = IDYES;
    CHECK(!Update_Ask(g_hwndFrame, NULL));
    CHECK(StrStrW(g_outside.szMessage, L"winfile.exe") != NULL);
    CHECK(!Install_Recover());
    CHECK(Holds(L"program\\winfile.exe", "old") && Holds(L"program\\pmshell.exe", "old"));
    CloseHandle(hFile);

    g_outside.nAnswer = IDYES;
    CHECK(Update_Ask(g_hwndFrame, NULL));
    CHECK(IsNew());
    CHECK(Holds(L"program\\pmshell-previous\\winfile.exe", "old"));
    Install_ForgetPrevious();
}

/* A virus scanner may take one away. */
static void a_file_that_has_gone_before_the_swap_changes_nothing(void)
{
    WCHAR szAbout[MAX_PATH];

    Prepare();
    CHECK_INT(Install_Lay(s_abZip, s_cbZip, RELEASE_VERSION(0, 99, 1), szAbout), 0);
    DeleteFileW(Fixture_Path(L"program\\pmshell-new\\winfile.exe"));
    CHECK_INT(Install_Swap(szAbout), IDS_UPDATE_NOTWRITTEN);
    CHECK(IsAsBefore());
}

/* They are written down twice in version.h. If they differed, a version would offer itself for ever. */
static void the_version_is_the_same_in_words_and_in_numbers(void)
{
    CHECK_INT(Release_ParseVersion(TEXT(VER_STRING), L""), RELEASE_VERSION(VER_MAJOR, VER_MINOR, VER_PATCH));
}

/* As the files are when the power goes off, before pmshell.exe has changed places, and after. */
static void an_update_that_was_cut_off_is_undone_at_the_next_start(void)
{
    int i;

    for (i = 0; i < 2; i++)
    {
        Prepare();
        g_outside.nAnswer = IDYES;
        CHECK(!Install_Recover());
        CHECK(Update_Ask(g_hwndFrame, NULL));
        CHECK(!Install_Recover());
        CHECK(MoveOne(L"program\\pmshell-previous\\added.lst", L"program\\pmshell-previous\\underway.lst"));
        if (i == 0)
        {
            CreateDirectoryW(Fixture_Path(L"program\\pmshell-new"), NULL);
            CHECK(MoveOne(L"program\\pmshell.exe", L"program\\pmshell-new\\pmshell.exe"));
            CHECK(MoveOne(L"program\\pmshell-previous\\pmshell.exe", L"program\\pmshell.exe"));
        }

        /* Not taken for an update that is done, nor thrown away. */
        CHECK(!Install_HasPrevious());
        Install_ForgetPrevious();
        CHECK(IsThere(L"program\\pmshell-previous\\winfile.exe"));

        CHECK(Install_Recover());
        CHECK(IsAsBefore());
        CHECK(!Install_Recover());
    }
}

static void what_cannot_be_put_back_yet_is_kept(void)
{
    HANDLE hFile;

    Prepare();
    g_outside.nAnswer = IDYES;
    CHECK(Update_Ask(g_hwndFrame, NULL));
    CHECK(MoveOne(L"program\\pmshell-previous\\added.lst", L"program\\pmshell-previous\\underway.lst"));

    hFile = CreateFileW(Fixture_Path(L"program\\README.md"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(!Install_Recover());
    CHECK(Holds(L"program\\pmshell-previous\\README.md", "old"));
    CHECK(Holds(L"program\\pmshell.exe", "old") && Holds(L"program\\winfile.exe", "old"));

    /* Another update has to wait for it. */
    g_outside.nAnswer = IDYES;
    CHECK(!Update_Ask(g_hwndFrame, NULL));
    CHECK(StrStrW(g_outside.szMessage, L"pmshell-previous") != NULL);
    CHECK(Holds(L"program\\pmshell-previous\\README.md", "old"));
    CloseHandle(hFile);

    CHECK(Install_Recover());
    CHECK(IsAsBefore());
}

static BOOL MayNot(HWND hwndOwner)
{
    (void)hwndOwner;
    return FALSE;
}

/* On F3: a folder that is not there, say. */
static void when_the_settings_cannot_be_taken_nothing_is_installed(void)
{
    Prepare();
    g_outside.nAnswer = IDYES;
    CHECK(!Update_Ask(g_hwndFrame, MayNot));
    CHECK(IsAsBefore());
}

/* The start takes the choice back for a while; a crash then must not forget it. */
static void a_crash_does_not_forget_who_is_the_shell(void)
{
    SetEnvironmentVariableW(L"PMSHELL_CRASHED", L"+4294967292c");
    CHECK_INT(Crash_LookBack(), CRASH_AGAIN);
    CHECK(Crash_WasChosen());
    SetEnvironmentVariableW(L"PMSHELL_CRASHED", L"4294967292");
    CHECK_INT(Crash_LookBack(), CRASH_ONCE);
    CHECK(!Crash_WasChosen());
    CHECK_INT(Crash_LookBack(), CRASH_NONE);
}

static BOOL s_fCancelled;

/* The search ends by itself; the zip waits at the gate. */
static void CancelTheZip(HWND hwndDlg)
{
    HWND hwndBar = GetDlgItem(hwndDlg, IDC_UPDATEBAR);
    WCHAR szText[128];
    int i;

    GetDlgItemTextW(hwndDlg, IDC_UPDATETEXT, szText, ARRAYSIZE(szText));
    if (StrStrW(szText, L"Getting") == NULL)
    {
        CHECK(!IsWindowVisible(hwndBar));
        OnNextDialog(CancelTheZip);
        return;
    }

    /* Half of it has come. The bar is still one of Windows', which a screen reader asks for that. */
    for (i = 0; i < 100 && SendMessageW(hwndBar, PBM_GETPOS, 0, 0) != 50; i++)
    {
        Sleep(10);
        SendMessageW(hwndDlg, WM_TIMER, 0, 0);
    }
    CHECK(IsWindowVisible(hwndBar));
    CHECK_INT(SendMessageW(hwndBar, PBM_GETPOS, 0, 0), 50);
    CHECK_INT(SendMessageW(hwndBar, PBM_GETRANGE, FALSE, 0), 100);
    GetClassNameW(hwndBar, szText, ARRAYSIZE(szText));
    CHECK_STR(szText, PROGRESS_CLASSW);
    s_fCancelled = TRUE;
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* The thread still works when the user has long gone on. What it brings is not wanted any more. */
static void a_zip_that_comes_after_cancel_is_not_installed(void)
{
    int i;

    Prepare();
    s_fCancelled = FALSE;
    g_outside.nAnswer = IDYES;
    g_outside.hWebGate = CreateEventW(NULL, TRUE, FALSE, NULL);
    OnNextDialog(CancelTheZip);
    CHECK(!Update_Ask(g_hwndFrame, NULL));
    CHECK(s_fCancelled);
    CHECK(IsAsBefore());

    SetEvent(g_outside.hWebGate);
    for (i = 0; i < 20; i++)
    {
        Sleep(10);
        Pump();
    }
    CHECK(IsAsBefore());
    CHECK_INT(g_outside.cMessages, 1);

    /* And the next one goes well. */
    g_outside.nAnswer = IDYES;
    CHECK(Update_Ask(g_hwndFrame, NULL));
    CHECK(IsNew());
    CloseHandle(g_outside.hWebGate);
    g_outside.hWebGate = NULL;
    Install_ForgetPrevious();
}

void Tests_Update(void)
{
    Test_Suite("Updates");

    RUN(the_newest_release_is_found_for_each_processor);
    RUN(a_release_without_our_zip_is_passed_over);
    RUN(the_version_is_that_of_the_zip_and_not_of_the_tag);
    RUN(a_file_from_somewhere_else_is_not_taken);
    RUN(a_zip_without_a_digest_is_still_found);
    RUN(an_answer_that_is_no_list_of_releases_finds_nothing);
    RUN(versions_are_compared_as_numbers);
    RUN(only_what_is_newer_or_was_replaced_is_news);
    RUN(a_string_in_json_is_read_with_all_it_can_hold);
    RUN(the_checksum_is_that_of_the_standard);
    RUN(every_kind_of_file_comes_out_of_a_zip);
    RUN(a_damaged_zip_gives_no_wrong_file);
    RUN(who_says_yes_gets_the_new_version);
    RUN(where_only_an_administrator_may_write_windows_is_asked);
    RUN(who_says_no_keeps_what_they_have);
    RUN(what_is_new_is_read_from_the_notes_of_all_later_releases);
    RUN(who_is_asked_can_read_what_is_new);
    RUN(who_has_the_newest_is_told_so);
    RUN(a_zip_that_is_not_right_changes_nothing);
    RUN(a_file_that_is_in_use_changes_nothing);
    RUN(without_a_connection_who_asked_is_told);
    RUN(by_itself_it_looks_every_so_many_hours_and_tells_in_a_balloon);
    RUN(by_itself_it_does_not_say_that_it_could_not_look);
    RUN(a_new_version_that_does_not_start_makes_way_for_the_old_one);
    RUN(an_old_file_that_is_still_held_is_not_taken_for_the_last_one);
    RUN(a_file_that_has_gone_before_the_swap_changes_nothing);
    RUN(the_version_is_the_same_in_words_and_in_numbers);
    RUN(an_update_that_was_cut_off_is_undone_at_the_next_start);
    RUN(what_cannot_be_put_back_yet_is_kept);
    RUN(when_the_settings_cannot_be_taken_nothing_is_installed);
    RUN(a_crash_does_not_forget_who_is_the_shell);
    RUN(a_zip_that_comes_after_cancel_is_not_installed);
}
