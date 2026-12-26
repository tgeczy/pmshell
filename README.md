# PMShell

A Program Manager for today's Windows, made to work with a screen reader.

PMShell shows the Start Menu the way Program Manager showed program groups:
every folder of the Start Menu is a group window, every shortcut in it is a
program item. It is one small program file, written in plain C against the
Windows API. Beside it goes `winfile.exe`, the File Manager of old Windows,
made to speak. Neither needs anything installed.

This is an early version. It runs beside Explorer as an ordinary program. It
does not replace the Windows shell yet; see "Not done yet" below.

## What it does

- Reads the user's Start Menu and the Start Menu shared by all users as one
  set of groups. A group and its items are real folders and shortcut files,
  so what you change here changes the Start Menu, and the other way round.
- Each group is an MDI window that holds a standard list of its items. The
  keyboard always rests on the list, each list has a name, and an item is
  always selected, so a screen reader reads the group and the item when you
  arrive.
- A search bar under the menu finds a program in any group.
- When PMShell is the shell in place of Explorer, Exit Windows on the File
  menu shuts down, restarts, signs out, locks, sleeps or hibernates, after
  asking which. Beside Explorer it is not shown.
- File Manager shows folders and files, and connects network drives (Disk
  menu). A screen reader gets the name of every folder, file and drive, and
  whether a folder is open.
- PMShell can open by itself after you sign in: F3 puts it in your Startup
  group, and takes it out again.
- Settings are kept in a text file, `%APPDATA%\PMShell\pmshell.ini`. Nothing
  is written to the registry.

## Keys

In a group:

| Key | What it does |
|---|---|
| Arrow keys, or a letter | Choose an item |
| Enter | Start the item |
| Ctrl+Shift+Enter | Start it as administrator |
| Alt+Enter | Properties of the item |
| F7 | Move the item to another group |
| F8 | Copy the item to another group |
| Delete | Delete the item, to the Recycle Bin, after asking |
| Applications key, Shift+F10 | Menu of the item |

Groups:

| Key | What it does |
|---|---|
| F6 | The list of all groups, each marked current, open or minimized; Enter opens the one you choose |
| Tab, Shift+Tab | From the group to the "Show all groups" button, to the Find box, and back |
| Ctrl+F6, Ctrl+Tab | Next group |
| Ctrl+Shift+F6, Ctrl+Shift+Tab | Previous group |
| Arrow keys, Home, End or a letter, on a minimized group | Go to another group |
| Enter on a minimized group | Open it |
| Ctrl+F4 | Minimize the group |
| Alt+W | The Window menu, which lists every group |
| Shift+F5 | Cascade |
| Shift+F4 | Tile |

Everywhere:

| Key | What it does |
|---|---|
| Ctrl+F | Go to the search box. The best match is shown and spoken as you type. Enter, Tab or Down Arrow goes to the results, Escape leaves them |
| Ctrl+N | New program item |
| Ctrl+Shift+N | New program group |
| Ctrl+R | Run a command |
| Ctrl+E | File Manager |
| F3 | Settings, and what starts when you sign in |
| F5 | Read the Start Menu again |
| F1 | The list of keys |
| Alt+F4 | Exit |

## Building

PMShell needs no library beyond what Windows itself provides, and it is
linked without the C runtime library. (File Manager has the runtime linked in.) It calls nothing newer than Windows
XP offers, so that it can be built for old versions of Windows as well; so
far it has only been run on Windows 11.

With Microsoft's compiler, from a Developer Command Prompt:

    build.cmd

With GCC for Windows (MinGW-w64, for example w64devkit), 64-bit or 32-bit:

    make

Both put `pmshell.exe` and `winfile.exe` in the `build` folder. Keep the two
together: PMShell looks for File Manager beside itself.

## Tests

    build.cmd test
    make test

Either builds one plain C program and runs it: 102 tests of PMShell's logic
and of the program itself, which is started on a desktop nobody sees and
driven by its keys. No test library, no screen reader and no window on
your screen. The tests write only inside a folder of their own, in a place
you can choose. See `tests\README.md`. A second, small program does the same
for File Manager: it asks for the names a screen reader would ask for.

## The source

PMShell is in `src`, File Manager in `winfile`. In `src` each file does one
thing:

| File | What it holds |
|---|---|
| `main.c` | Where the program starts |
| `app.c` | Bringing the program up, passing it one message, taking it down |
| `frame.c` | The main window and where every command arrives |
| `workspace.c` | All the group windows together |
| `group.c` | One group window and its list |
| `toolbar.c` | The bar under the menu, and the Tab key round the window |
| `search.c` | The search box and its results |
| `itemops.c` | The commands that act on an item or a group |
| `dialogs.c` | The small dialogs |
| `exitwin.c` | The Exit Windows dialog |
| `settingsdlg.c` | The Settings dialog |
| `logon.c` | What starts when the user signs in |
| `shortcut.c` | Writing shortcut files |
| `startmenu.c` | Reading and writing the Start Menu |
| `model.c` | Groups and items as plain data |
| `settings.c` | The settings file |
| `a11y.c` | What a screen reader needs from a plain list |
| `sysint.c` | Every place PMShell reaches outside itself: message boxes, starting programs, file operations, leaving Windows |
| `util.c` | Memory, strings, paths, message boxes |
| `nocrt.c` | The two routines a compiler needs when there is no C runtime |
| `lang\en-US.rc` | Every word the program shows |

## Not done yet

- PMShell as the shell of Windows in place of Explorer, as a third choice
  on F3.
- The duties of a shell: starting the programs that start with Windows, and
  whatever else Explorer does that would be missed.
- Apps from the Microsoft Store, which have no shortcut in the Start Menu.
- The dialogs of File Manager have not been gone through with a screen reader,
  and what it tells one is in English only.

## Where it comes from

PMShell is a fork of [Program Manager II](https://github.com/Vortesys/Program-Manager-II)
by Vortesys (Brady McDermott), under the MIT License. The icons, the way to
the system's Run dialog and the starting point of the frame and its menus are
from there; the rest was written anew for this fork.

Showing the Start Menu's folders as groups is an idea from the Program
Manager by bhuebschen. No code was taken from it.

File Manager, in `winfile`, is Microsoft's own, released under the MIT License,
in the version [kept up by Hermann Schinagl](https://github.com/schinagl/winfile).
Added here: `wfa11y.c`, which gives a screen reader its names, the few lines
that call it, three small corrections for GCC, a `Makefile` and the tests.

The keys and the behaviour follow the Program Manager of Windows NT. No code
was taken from it.

## License

MIT. See `LICENSE.txt`, and `winfile\LICENSE` for File Manager.
