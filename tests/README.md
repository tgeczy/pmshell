# PMShell tests

One plain C program that tests PMShell. It needs no test library, no
script language and no screen reader, and it shows nothing on the screen.

## Why they exist

Every fault found while PMShell was first tried with a screen reader was a
plain fact about keys and focus: Down Arrow dead in a group of one row, a
minimized group with no name, F7 in the search box moving an item nobody
was looking at, a Delete box that Escape could not close. Such facts can be
checked by a program. These tests pin them, so that a later change cannot
quietly bring one back.

## What they are

There are two kinds, in one program.

**Plain logic.** Strings and paths, the groups and items as data, reading a
Start Menu into groups, the settings file.

**The program itself, driven by its keys.** The tests start the real
PMShell, made from the very same source files, on a desktop of its own that
nobody sees. They press keys and then look: where is the keyboard, which
group is current, which item is selected, what does a control call itself
to a screen reader, what was PMShell about to start or delete.

A key press in a test goes through `App_ProcessMessage`, the same function
every message of the real program goes through. Nothing is sent to the real
keyboard, so the tests cannot type into whatever you are working in.

## What they do not check

They do not hear speech. They check what PMShell tells a screen reader (the
name of a list, the name lent to the workspace, where the focus is), not
what a given screen reader then says. A change to how things are announced
still wants a listen with a real screen reader.

## Running them

With Microsoft's compiler, from a Developer Command Prompt:

    build.cmd test

With GCC for Windows:

    make test

Either builds the tests and runs them. The program can also be run on its
own:

    pmshell_tests [--work FOLDER] [--keep] [--part N M]

`--part 1 4` to `--part 4 4` are a quarter of the suites each, to run at the same
time; only the four together are every test. A test that takes longer than a
second and a half is named, as it is most likely waiting for something.
File Manager's tests, `winfile_tests`, take `--part` too: four parts at the same
time need half a minute instead of one and a half. Each needs a `--work` folder of its own.

It ends with 0 if every test passed and with the number of failed tests
otherwise, so a build script can stop on a failure. It ends with 98 if it
could not set itself up and with 99 if a test hung.

## Where they write

No folder is written into the tests or into the program that runs them.

The tests need a place to make a Start Menu and a settings file of their
own. You say where with `--work FOLDER`, or as the second word to the build
script:

    build.cmd test D:\scratch
    make test TEST_WORK=D:/scratch

Without it the build scripts use the build folder, and the program run on
its own uses the temp folder of the system.

In that place the tests make one folder, named `pmshell-tests-` and the
number of the run. Everything they write is inside it, and it is the only
thing they remove when they are done. If a folder of that name is already
there, they stop rather than touch it. `--keep` leaves the folder in place
to look at.

They never read or change your real Start Menu, and never your own
`pmshell.ini`. The tests of what opens folders need a registry: for them one
key, `HKCU\Software\PMShell tests` and the number of the run, stands in for all
of `HKEY_CURRENT_USER`, and is deleted when they are done.

## How a test reads

    static void enter_on_a_minimized_group_opens_it_and_starts_nothing(void)
    {
        Fixture_Reset();
        GoToMinimizedAccessories();

        Key(VK_RETURN, 0);

        CHECK_STR(Focus(), L"list of Accessories");
        CHECK_INT(g_outside.cLaunches, 0);
    }

The name of the function is the sentence that must be true; it is printed
with spaces for the underscores. `Fixture_Reset` gives every test the same
start: a fresh Start Menu, Main open with the keyboard on its first item,
every other group minimized.

## The files

| File | What it holds |
|---|---|
| `test.h` | The whole framework: `RUN`, `CHECK`, `CHECK_STR`, `CHECK_INT` |
| `test_main.c` | Runs everything, reads the command line, stops a hung test |
| `fixture.h`, `fixture.c` | The test Start Menu (drawn in `fixture.h`), PMShell on the hidden desktop, `Key` and `Type`, the looking functions, and the stand-ins |
| `test_util.c` | Strings, paths, names, command lines |
| `test_model.c` | Groups and items as data |
| `test_startmenu.c` | Reading the Start Menu |
| `test_settings.c` | The settings file |
| `test_lists.c` | Inside a group: moving, and the commands on an item |
| `test_groups.c` | Between groups: minimized groups, the list of groups, new groups, F5 |
| `test_looks.c` | The size of the icons, the colour of a group, and what is behind the groups |
| `test_search.c` | The search box and its results |
| `test_apps.c` | The Windows Apps group |
| `test_desktop.c` | The Desktop, Windows+D, and Ctrl+Tab between open windows |
| `test_toolbar.c` | The bar, the Tab key, and commands of the menu |
| `test_exitwin.c` | Exit Windows, and the way to File Manager |
| `test_settingsdlg.c` | The Settings dialog, and what starts at sign-in |
| `test_shell.c` | PMShell in place of Explorer |
| `test_switcher.c` | The list of open windows, Alt+Tab |
| `test_screens.c` | Windows+P |
| `test_shortcutkeys.c` | The keys of shortcuts, and more of Explorer's keys |
| `test_numberkeys.c` | Windows+1 to Windows+0, and which window is of which program |
| `test_follow.c` | Groups follow the disk |
| `test_inputpanel.c` | Emoji, clipboard, dictation and the touch keyboard |
| `test_status.c` | Volume, network, battery and clock |
| `test_tray.c` | The notification area and balloons |
| `test_openreg.c` | Which program opens folders |
| `test_foldertalk.c` | Opening folders for other programs, as Windows XP asks for it |

## The stand-ins

PMShell reaches outside itself in a few places: a message box, starting a
program, a file operation done by the shell, a property sheet, the Run
dialog, leaving Windows. All go through one table, `g_sysint` in
`src/sysint.c`. The tests put their own functions in that table. Those note
what was asked, in `g_outside`, and do the harmless part: a delete really
deletes the file, but in the test Start Menu and without the Recycle Bin;
starting a program only notes its path; leaving Windows only notes the way. The
real one ends the session at once, even from a hidden desktop, so nothing in the
tests may call it.

PMShell's own dialogs are the real ones. A dialog stops the program until
it is closed, so a test says beforehand what to do in the next one:

    OnNextDialog(PickGames);
    Key(VK_F8, 0);
    CHECK(DialogCameUp());

A dialog that no test announced is cancelled and counted in
`g_outside.cStrayDialogs`, so it fails a test instead of hanging the run.

## Adding a test

Write a function in the file that fits, name it after what must be true,
start it with `Fixture_Reset()` if it drives the program, and add a `RUN`
line for it at the bottom of the file. A new file needs its `Tests_...`
function declared in `test.h` and called in `test_main.c`.

When a fault is found by ear or by hand, write the test that would have
caught it before fixing it, and watch it fail first.

One test of File Manager, `devices_on_the_network_are_shown_if_wanted`, answers a search of the network as a device
would. The firewall of Windows may show a box about `winfile_tests.exe` for that. It can be closed: the test does
not need anything from outside.
