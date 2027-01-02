# PMShell

A Program Manager for today's Windows, inspired by Windows 3.11 and made for
Windows 2000 to 11, that works with a screen reader. Plain
C against the Windows API, one program file, no dependencies.

Read these instead of guessing; they are kept current:

- `README.md`: what it does, every key, the table of source files, what is not done yet.
- `tests/README.md`: how the tests work and how to add one.
- The comment at the top of each header in `src`: what that module is for.

## Build and test

Microsoft's compiler, from a Developer Command Prompt (or after `vcvars64.bat`):

    build.cmd
    build.cmd test

For Windows on ARM: `gh workflow run arm64.yml`, on GitHub's own ARM computer, tests included. The zip for ARM
gets the programs that run leaves behind.

GCC (w64devkit, 64-bit or 32-bit, with its `bin` folder on the PATH):

    make
    make test

`make OUT=build/gcc` keeps the GCC output apart from Microsoft's. Warnings are
errors in both builds, so a change is done when both compile and pass.

**Test once, at the end.** Finish the whole piece of work, reviews and their fixes
included, and then run all tests once, on the final code. Until then only compile,
and run at most the one suite that a change touches. Words, help and notes need no
test run. Windows XP gets its run once per release. A new test checks something
really different: one solid test is worth more than ten that look alike.

**On Tomi's own computer only compile, never run a test**: nobody sees the hidden
desktop, but every message box on it is heard. `make`, `build.cmd`, and with
`NORUN=1` also `build.cmd test`, are silent. The test programs run in a virtual
machine without a sound device.

## Rules of the code

- **No C runtime.** PMShell is linked without it. Use the Windows API and
  `util.c`; `nocrt.c` holds only what the compiler itself asks for. The tests
  may use the runtime.
- **Nothing newer than Windows XP** in the API calls, nor in what File Manager
  asks of the C runtime (`winfile/src/wfxp.c`). What Windows 2000 lacks of that has a
  stand-in in `src/win2000.c`; a new one is needed only if the 32-bit version does not start there.
- **Each file does one thing.** Shared code goes in a module of its own, not in
  a second copy.
- **Words the user sees** go in `src/lang/en-US.rc`, not in the C files.
- **Reaching outside the program** (message boxes, launching, file operations,
  system dialogs) goes through the `g_sysint` table in `src/sysint.c`, so the
  tests can stand in for it.
- **Every message** goes through `App_ProcessMessage`, in the program and in
  the tests alike.
- **Nothing another program sends is believed.** What a message brings is never used as an address: a thread hands
  memory to a window through `src/parcel.c`. Counts, sizes and text from messages, files, the registry and servers
  are checked before they are used, and a value that makes no sense is refused.
- **Settings** go in `pmshell.ini`, never in the registry. The exceptions are what
  Windows has to know, for this user only: the `Shell` value, the marks that the
  startup programs have run, and what is taken out of the RunOnce keys as it runs (`src/shell/logonreg.c`), and what opens folders and archives, the name
  `pmshell` and, on Windows XP, whether Explorer opens its windows in a program
  of their own (`src/shell/openreg.c`), and PMShell's folder in the PATH of this user (`src/shell/pathvar.c`).
  The groups of the old Program Manager are read from there, and those of this user are deleted if the user says so after
  importing them (`src/exchange/groupreg.c`). If an administrator chooses PMShell for all users, the
  `Shell` value goes to every account, with a note of it in `HKLM\SOFTWARE\PMShell` (`src/shell/allusers.c`);
  the `Shell` value of the computer itself stays Explorer, or Explorer comes up without a taskbar for whoever goes back to it.
  Only `src/whichwindows.c` reads the number of the last update of Windows there.
  No other file touches the registry. All of it is undone
  when Explorer is chosen again, but for the marks, which Windows drops at sign-out.
- **What takes the rights of an administrator** goes through `AdminJob_Do` in `src/shell/adminjob.c`, which
  gets them for that one thing if PMShell does not have them. Never only fail for want of rights.
- **Keys that work in every program** are taken through `g_sysint.TakeHotKey`, never
  directly: a test that took Alt+Tab for real would take it from the user.
- **`winfile/` is Microsoft's File Manager** and has rules of its own: it uses the C
  runtime, and its code is changed as little as possible. What we add goes in files
  of ours, like `wfa11y.c`, `wfaddress.c`, `wfapps.c`, `wfback.c`, `wfbook.c`, `wfcolumns.c`, `wfdeskmenu.c`, `wfenlarge.c`, `wfgotoset.c`, `wfheads.c`, `wfinks.c`, `wflabels.c`, `wflink.c`, `wfmark.c`, `wfmenu.c`, `wfnetcast.c`, `wfnetclip.c`, `wfnetdav.c`, `wfnetdavput.c`, `wfnetdevice.c`, `wfnetdeviceput.c`, `wfnetdrive.c`, `wfnetfetch.c`, `wfnetfile.c`, `wfnetfind.c`, `wfnetftp.c`, `wfnetftplist.c`, `wfneticon.c`, `wfnetindex.c`, `wfnetjobs.c`, `wfnetline.c`, `wfnetlocal.c`, `wfnetmenu.c`, `wfnetplace.c`, `wfnetprogress.c`, `wfnetqueue.c`, `wfnetsave.c`, `wfnetsend.c`, `wfnetshare.c`, `wfnetspeed.c`, `wfnettree.c`, `wfnettrust.c`, `wfnetupnp.c`, `wfnetvault.c`, `wfnetview.c`, `wfnetweb.c`, `wfnetwho.c`, `wfnetwork.c`, `wfonce.c`, `wfopenwith.c`, `wfpair.c`, `wfpictures.c`, `wfrecycle.c`, `wfshow.c`, `wfsort.c`, `wfsplit.c`, `wftoolpics.c` and `wfup.c`.
- **Nothing that ends the session is ever run from a test or a probe**: sign out,
  shut down, restart, sleep. A hidden desktop does not hold it back.

## Accessibility comes first

- The keyboard always rests on something that has a name, and a list always has
  an item selected. The helpers are in `src/a11y.c`.
- No dead keys: a key that does nothing sounds like a broken program.
- A fault found by ear or by hand gets a test that fails first, then the fix.
- The tests check names and focus, not speech. A change to what is announced
  still needs a listen with a real screen reader; say so if that was not done.

## When something changes

- A new or changed key: update the key tables in `README.md` as well, the list of
  keys in `en-US.rc`, and `help/keys.htm`.
- What a topic in `help` describes: change the topic, then `make help` and commit
  the new `pmshell.chm` with it. File Manager has its own, in `winfile/help`: `winfile.chm`.
- A new source file: add it to the table in `README.md`. Both builds pick up
  `src/*.c`, `src/*/*.c` and `tests/*.c` by themselves. It goes in the folder of `src`
  it belongs to, and no two files have the same name: they include each other by name alone.
- The notes of a release have a section `## In short`: what is new in that version only, in plain
  text without Markdown. PMShell shows it as it is before an update (`src/update/release.h`).
- No code is taken from Windows NT's Program Manager or from the projects listed
  under "Projects we learned from" in `README.md`: they are there for facts and
  ideas. A project that teaches us something is added to that list. Keep the
  Vortesys copyright lines.

## Notes

<!-- Decisions and surprises that the code does not explain. -->
