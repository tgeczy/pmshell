/*
 * TEST_MODEL.C
 *   Groups and items as plain data: adding, finding, putting in order.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "model.h"

static void the_group_of_programs_itself_comes_first(void)
{
    PMMODEL model = { 0 };

    Model_AddGroup(&model, L"Zoo", L"Zoo");
    Model_AddGroup(&model, L"", L"Main");
    Model_AddGroup(&model, L"Apps", L"Apps");
    Model_SortGroups(&model);

    CHECK_INT(model.cGroups, 3);
    CHECK_STR(model.ppGroups[0]->pszName, L"Main");
    CHECK_STR(model.ppGroups[1]->pszName, L"Apps");
    CHECK_STR(model.ppGroups[2]->pszName, L"Zoo");

    Model_Free(&model);
}

/* As Explorer orders names: "Tool 2" before "Tool 10", and case does not count. */
static void names_with_numbers_are_ordered_by_their_value(void)
{
    PMMODEL model = { 0 };
    PMGROUP *pg = Model_AddGroup(&model, L"", L"Main");

    Model_AddItem(pg, L"Tool 10", L"a");
    Model_AddItem(pg, L"tool 2", L"b");
    Model_AddItem(pg, L"Alpha", L"c");
    Model_SortItems(pg, 0);

    CHECK_STR(pg->pItems[0].pszName, L"Alpha");
    CHECK_STR(pg->pItems[1].pszName, L"tool 2");
    CHECK_STR(pg->pItems[2].pszName, L"Tool 10");

    Model_Free(&model);
}

/* The search results keep their best matches in front by sorting only the rest. */
static void sorting_from_an_item_on_leaves_the_ones_before_it_alone(void)
{
    PMMODEL model = { 0 };
    PMGROUP *pg = Model_AddGroup(&model, L"", L"Main");

    Model_AddItem(pg, L"Zebra", L"a");
    Model_AddItem(pg, L"Yak", L"b");
    Model_AddItem(pg, L"Cat", L"c");
    Model_AddItem(pg, L"Ant", L"d");
    Model_SortItems(pg, 2);

    CHECK_STR(pg->pItems[0].pszName, L"Zebra");
    CHECK_STR(pg->pItems[1].pszName, L"Yak");
    CHECK_STR(pg->pItems[2].pszName, L"Ant");
    CHECK_STR(pg->pItems[3].pszName, L"Cat");

    Model_Free(&model);
}

static void a_group_is_found_by_its_folder_whatever_the_case(void)
{
    PMMODEL model = { 0 };
    PMGROUP *pg = Model_AddGroup(&model, L"Tools\\Deep", L"Tools, Deep");

    CHECK(Model_FindGroup(&model, L"tools\\deep") == pg);
    CHECK(Model_FindGroup(&model, L"Tools") == NULL);
    CHECK_INT(Model_IndexOfGroup(&model, pg), 0);
    CHECK_INT(Model_IndexOfGroup(&model, NULL), -1);

    Model_Free(&model);
}

static void an_item_is_found_by_its_path_whatever_the_case(void)
{
    PMMODEL model = { 0 };
    PMGROUP *pg = Model_AddGroup(&model, L"", L"Main");

    Model_AddItem(pg, L"One", L"x\\One.lnk");
    Model_AddItem(pg, L"Two", L"x\\Two.lnk");

    CHECK_INT(Model_FindItemByPath(pg, L"X\\TWO.LNK"), 1);
    CHECK_INT(Model_FindItemByPath(pg, L"x\\Three.lnk"), -1);

    Model_Free(&model);
}

/* More items than one block of memory holds, so the array has to grow. */
static void a_group_takes_as_many_items_as_come(void)
{
    PMMODEL model = { 0 };
    PMGROUP *pg = Model_AddGroup(&model, L"", L"Main");
    int i;

    for (i = 0; i < 100; i++)
        CHECK(Model_AddItem(pg, L"Item", L"path"));

    CHECK_INT(pg->cItems, 100);

    Model_ClearItems(pg);
    CHECK_INT(pg->cItems, 0);

    Model_Free(&model);
    CHECK_INT(model.cGroups, 0);
}

static void a_new_item_belongs_to_no_other_group_and_a_new_group_starts_minimized(void)
{
    PMMODEL model = { 0 };
    PMGROUP *pg = Model_AddGroup(&model, L"Games", L"Games");

    Model_AddItem(pg, L"Solitaire", L"path");

    CHECK(pg->pItems[0].pgHome == NULL);
    CHECK_INT(pg->nState, GS_MINIMIZED);
    CHECK(pg->hwnd == NULL);
    CHECK(!pg->fResults);

    Model_Free(&model);
}

void Tests_Model(void)
{
    Test_Suite("Groups and items as data");

    RUN(the_group_of_programs_itself_comes_first);
    RUN(names_with_numbers_are_ordered_by_their_value);
    RUN(sorting_from_an_item_on_leaves_the_ones_before_it_alone);
    RUN(a_group_is_found_by_its_folder_whatever_the_case);
    RUN(an_item_is_found_by_its_path_whatever_the_case);
    RUN(a_group_takes_as_many_items_as_come);
    RUN(a_new_item_belongs_to_no_other_group_and_a_new_group_starts_minimized);
}
