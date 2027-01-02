# PMShell

A Program Manager for today's Windows, inspired by Windows 3.11 and made for
Windows 2000 to 11. It works with the keyboard alone, and with a screen reader.

Every folder of your Start Menu is a group window, and every shortcut in it is a
program item, the way Program Manager showed them. With it comes a File Manager:
Microsoft's own from old Windows, made to speak and brought up to date.

PMShell runs beside Explorer as an ordinary program. If you choose so, it takes
the place of Explorer: then there is no taskbar and no Start button, and PMShell
opens your programs, folders and notifications itself.

It is an early version, one small program written in plain C. Nothing has to be installed.

**Contents:**
[Getting started](#getting-started) ·
[Accessibility first](#accessibility-first) ·
[Words that are easy to mix up](#words-that-are-easy-to-mix-up) ·
[Program Manager](#program-manager) ·
[File Manager](#file-manager) ·
[In place of Explorer](#in-place-of-explorer) ·
[As administrator](#as-administrator) ·
[New versions](#new-versions) ·
[Settings](#settings) ·
[Keys](#keys) ·
[Building](#building) ·
[The source](#the-source) ·
[Not done yet](#not-done-yet) ·
[Where it comes from](#where-it-comes-from)

## Getting started

1. Get a zip from the [releases](https://github.com/tgeczy/pmshell/releases):

   | Zip | For |
   |---|---|
   | `64bit` | Most computers |
   | `arm64` | Windows on ARM, as on computers with a Snapdragon processor |
   | `32bit` | Old computers, back to Windows 2000 with Service Pack 4 |

2. Unpack it into a folder of its own, and keep its files together: `pmshell.exe`, the
   File Manager `winfile.exe`, and the help for each, `pmshell.chm` and `winfile.chm`.
3. Start `pmshell.exe`.

Then try these:

- **F6** lists all your groups. Type the first letters of one and press Enter.
- **The arrow keys** go through its programs, and **Enter** starts one.
- **Ctrl+F** finds a program in any group as you type, or a setting of Windows.
- **Ctrl+E** opens File Manager.
- **F3** has the settings.
- **F1** opens the help, which begins with First steps. On a command of a menu, F1 is about that command.

Nothing in Windows changes until you choose so on F3. When you know your way
around, read [In place of Explorer](#in-place-of-explorer).

If something does not work, the help has a topic for that, "If something is not as
you expect". If that does not do it, [write to us](https://github.com/tgeczy/pmshell/issues).

## Accessibility first

There are quite a few shells for Windows that anyone can download, and nearly
all of them care very little about accessibility. Some care zero. There are
buttons without a name, lists that say nothing to a screen reader, and places
that the keyboard never gets to. Those who cannot see the screen, or cannot use a
mouse, are not even an afterthought there: they are not thought of at all.

PMShell was made in part out of the frustration with that. Here a screen reader
and the keyboard are where the work begins, not something for a later version.
If something in PMShell cannot be reached or is not read, that is a bug like any
other, and it gets fixed like one.

It begins with Program Manager for a reason. In Windows 3.1 it was the simplest
shell that Microsoft ever shipped, the Start screen of Windows 8 aside: groups,
and the programs in them. Every part of it had a name and a key. That is a
legacy long forgotten, and it is still a good one to build on.

## Words that are easy to mix up

| This | is | and not |
|---|---|---|
| A group | A window in PMShell with programs in it, a folder of the Start Menu | |
| A workspace | A choice of groups, such as those for work. It changes only what PMShell shows | A virtual desktop, which holds the windows of your programs |
| A virtual desktop | A set of open windows, such as browser and mail. Windows+Ctrl with the arrows goes to the next | The Desktop |
| The Desktop | The window with the files and shortcuts on your Windows desktop. There is one | |
| Main | The group of the programs that are in no folder of the Start Menu | Home, the first workspace, which shows every group |
| Split, in File Manager | How wide the folder tree is, beside the files of the one folder chosen in it | Two folders |
| Two folders side by side, Ctrl+2 in File Manager | Two windows, each with its own folder, its own tree and its own files. F8 copies from one to the other | Split |
| A number key | Windows+1 to Windows+0: starts the program, or goes to its window | The shortcut key of a program item, such as Ctrl+Alt+N, which starts it |

## Program Manager

### Groups and items

- PMShell reads your own Start Menu and the one shared by all users as one
  set of groups. They are real folders and shortcut files,
  so what you change here changes the Start Menu, and the other way round.
  A program with the same shortcut in both is shown once, and your own
  shortcut is the one that counts.
- **Ctrl+N** makes a program item, with its command line, working directory,
  shortcut key and icon in one dialog. **Ctrl+Shift+N** makes a group.
- **Ctrl+V** makes items of the files you have copied in File Manager or Explorer.
- **F7** moves an item to another group and **F8** copies it. **F2** renames, and **Delete**
  puts it in the Recycle Bin.
- **Ctrl+Up and Ctrl+Down** put the items in an order of your own. Sort This Group on the
  Window menu has other orders, such as those you open most often first.
- **Every group has a picture**, and Change Group Icon on the File menu has more of them. It can also be a photo
  of yours, BMP or JPEG: the middle of it becomes the icon.
- **Every group can have a color** behind its items: Group Background Color on the File menu has a list of colors with
  names, and Other has all the rest. The names of the items are black or white, whichever reads better on it.
- **The icons have four sizes**, from small to extra large: choose one on the tab Groups of F3. What is behind the groups is
  chosen there too: a plain color, one of eight small patterns, or a picture of your own, BMP or JPEG.
  With high contrast, the colors of Windows hold everywhere.
- **Old groups come along**: the Program Group Import Wizard reads the .GRP files of Windows 3.1, a whole
  PROGMAN.INI, and the groups of Windows NT and 2000, out of a .reg file or the registry of this computer. What you
  have already is not doubled, and nothing is written before you have read what will happen.
- **And groups go out again**: the Program Group Export Wizard makes folders of shortcuts of them, for another PMShell,
  or files for the real Program Manager: .GRP for Windows 3.1, .reg for Windows NT and 2000.
- Each group is a window of its own, and Ctrl+Tab goes between those that are open.
  F3 can have one group take the place of the other instead. At the next start the groups
  are open again that you had open.

### Workspaces

If you have many groups, you can make sets of them with names, such as Work and
Music, and see only one set at a time. Turn this on with Use workspaces, on the tab Groups of F3;
it is off at first. Ctrl+1 is Home, with every group, and Ctrl+2 to Ctrl+9 and Ctrl+0 are yours. A workspace only
chooses what is shown: a group you take out of one is still there. Order of Workspaces, on the Workspace menu,
puts them in another order.

### The Desktop

It is a window beside the groups, with everything that is on your Windows desktop:
shortcuts, documents, downloads and folders. Your own folder, with your documents, pictures,
music and downloads, and the Recycle Bin are there too. They can be opened, but not moved, renamed
or deleted. This PC, Network and Control Panel come as well if you have them
shown in the desktop icon settings of Windows; what you hide there is left out.

The menu that Explorer has on an empty spot of the desktop, with New, Personalize and what programs have
added, is at the end of the menu of each item there: Desktop Menu. A right click between the items opens it at once.

### Apps of the Microsoft Store

They have no shortcut in the Start Menu. F3 can add a Windows Apps group for them. In place of
Explorer that takes Windows 11, or an up-to-date Windows 10; [see below](#settings-and-the-apps-of-the-microsoft-store).

## File Manager

Ctrl+E opens it in the folder you were in last. Its window has the folder tree on one
side and the files of the chosen folder on the other; Tab goes between them and the drives.
It has a help of its own on F1, and Shift+F1 lists its keys. [The most useful ones](#in-file-manager) are below.

### Get to a folder

- **F4**, as in Explorer, **Alt+D** or **Ctrl+L** goes to the address bar, with the path of the folder to be read, copied
  or typed. It lists what begins like that as you type, and before that the last ten folders you typed
  and the drives. Show Address Bar on the View menu keeps it there. The Disk menu opens with Alt+K.
- **Ctrl+G** goes to a folder by a part of its name, and says the best match as you type. It reads the
  names of the folders when you first need them; F3 says on which drives.
- **Drives** are read with their labels.

### Select files

- **Shift with the arrows** selects files that follow each other, and **Ctrl+A** all.
- **Shift+F8** selects one by one: the arrows only go through the files, Space selects one or takes it
  out, and a screen reader says first whether a file is selected. Escape ends it, and the files stay selected.
- **Ctrl+Space** does so without Shift+F8, if you mark Open several files at once on F3. Ctrl with Up and Down
  goes on without changing what is selected, and Enter opens all that are.

### Copy, move and delete

- **F8** copies and **F7** moves: type where to. Ctrl+C, Ctrl+X and Ctrl+V work as well, also with other programs.
- **Ctrl+2** puts the two folders you used last side by side, or the one you are in twice, and F6 goes from one to the other. F8 and F7 then have the other folder
  filled in, so Enter is enough. Ctrl+2 a second time, or Ctrl+1, goes back to one folder.
- **Delete** puts files in the Recycle Bin; **Shift+Delete** deletes them for good, and the title of its dialog
  says so. It asks once, with the name of the file, and the keyboard is on OK.

**Split or two folders?** Split, on the View menu, is a slider for the width of the folder tree in one window. Both sides of
that window belong to the same folder. For the files of two folders at a time, press Ctrl+2: that is two windows, each with its own tree and files.

### Open files

Enter opens a file with its program. The Applications key has Open With, with the programs for that kind of file, and all that
Windows and other programs have for it: with 7-Zip installed, 7 opens its menu.

### Details and order

- With its details shown, a file is read as a whole line. **Right Arrow** goes to its size alone, then its
  date, time and attributes; Up and Down stay in that column, and a thin frame shows where you are.
  Left Arrow back past the name reads whole lines again.
- **Ctrl+N, Ctrl+T, Ctrl+I and Ctrl+D** sort by name, type, size and date, the newest first; Ctrl+R has the oldest first.
  File Manager remembers this for each folder; the others are sorted by name, or as you say with Sort All Folders Like This.
  It keeps this in `winfile.ini` by a number that Windows gives the folder, never by its name.
- The details have headings, and a click on one sorts by it. Their order changes only while
  Arrange Columns on the View menu is on, by dragging a heading or with Shift+Left and Shift+Right.
  The name stays first. Usual Column Order puts them back.
- If your screen reader counts the files by itself and you hear "3 of 20" twice, press F3 and take the
  mark off Number the items for screen readers.
- On a scaled screen the pictures of the toolbar, the drives, the folders and the files are as fine as the letters, and
  keep their shape. In Windows Vista to 8.1, Windows enlarges the whole window from 150 per cent on, and it stays soft.

### Other computers, and servers

Ctrl+Shift+K, or Network and Devices on the Disk menu, lists the computers on your own network and their shared folders.
Those without a password open at once, and a shared folder can have a drive letter. What is not
found by itself you can add by its name or address, and F2 gives it a name of your own. These can be added too:

| Address | What you can do |
|---|---|
| A web server with an "Index of" page | Go through it like a folder. Songs play from the web in your own player; everything else opens in the browser; Ctrl+S saves a file |
| WebDAV, as Nextcloud has it | Open and save files, and put your files and folders there with Ctrl+V, or files with Ctrl+U |
| FTP, such as ftp://ftp.gnu.org | Save files, and put your files and folders there with Ctrl+V, or files with Ctrl+U or the Upload button, where the server allows it |

Ctrl+2, or the Local Folder button, puts a folder of this PC beside that of the server. F6 goes from one to the
other, Ctrl+U sends what is selected there, and Ctrl+S saves into it.

What you upload or save with Ctrl+S goes on while you do something else, one after the other. An icon beside the clock
says how much is there, how fast it goes and about how long it will take. Enter on it, or Ctrl+J in the
Network window, opens the list of transfers, with a bar that has the percentage on it, and with Pause and Cancel. You can close the Network window meanwhile.

Devices that are plugged in but have no drive letter, such as a phone, a music player or a braille notetaker, come first
in the same list. Enter opens their folders and files, Ctrl+S saves from them, Ctrl+U and Ctrl+V put files and folders on
them (from Windows Vista on), and Alt+Enter has the properties. With a mark on F3, media servers, receivers and other DLNA and UPnP
devices of your network are listed too; you can go through the servers, and open the page that many devices have about themselves.

Ctrl+C and Ctrl+V copy files and whole folders between a server and File Manager, and Ctrl+S saves them where
you say. Shift+F10 has a menu, with Open With for files. If a server wants a password, Windows asks for it.
The connection to an FTP server is encrypted (FTP over TLS) if the server can do that. If it
cannot, the question for your password says so, and an address with ftps:// never goes
there without. SFTP, which is FTP over SSH, is not there.

## In place of Explorer

F3 has three choices for what starts when you sign in:

- **Explorer**: Windows as it comes.
- **Explorer, then PMShell (after logon)**: PMShell is put in your Startup
  group.
- **PMShell in place of Explorer (integrated)**: PMShell is the shell. There is
  no taskbar and no Start button. What is on your desktop is in a window.

The third is for your account and needs no administrator rights. If you are an
administrator, check **For all users of this computer** below it, and every
account gets PMShell at its next sign-in, new accounts too. Each of them can choose
Explorer again for themselves on F3, and you can give it back to all of them.
PMShell has to be in a folder that everybody can open. If it is in one of yours,
it tells you so and offers to copy itself to `C:\PMShell`, or where you like.

As the shell, PMShell starts the programs that start with Windows, has Exit
Windows on the File menu and on Alt+F4, and does what Explorer did. In short:

| Explorer had | Here it is |
|---|---|
| The Start Menu | The groups, and Ctrl+F, which finds the settings of Windows too |
| The taskbar | The list of open windows: Alt+Tab, or Windows+Tab for one that stays |
| Programs on the taskbar | Windows+1 to Windows+0, for the programs you choose |
| The icons beside the clock, and the clock | The list on Windows+B |
| Notifications | Windows+N |
| The desktop | The Desktop window, Windows+D |
| Folder windows | File Manager, Windows+E |
| Shut down, restart, sign out | Exit Windows: Alt+F4 in PMShell. A list, or on F3 buttons with pictures as in Windows XP, where the arrow keys go from one to the next. When updates of Windows wait, also Update and shut down, and Update and restart |

### Windows and desktops

- **Alt+Tab** opens a list of the open windows. The list has the keyboard while
  you hold Alt, and a window comes to the front only when you let go. So you can
  pass over a game that takes hold of the keyboard whenever it is in front. This
  is for Windows 11 24H2 and later. Older versions of Windows have a list of
  their own that works without Explorer, and there it stays, unless you choose
  PMShell's on F3. PMShell can also leave itself out of its list, for who goes to
  it by its own keys.
- **Folders open in File Manager**: `c:\` typed in the Run dialog, or a folder
  another program asks Windows to open. F3 can leave them to Explorer's own
  windows instead. If you have set a file manager of your
  own for folders, that is left alone. "Show in folder" of a browser and other
  programs opens File Manager too, with the file selected.
- **More than one desktop**, in every version of Windows: Windows+Ctrl+D makes a
  new one, Windows+Ctrl with the arrows goes from one to the next, and
  Windows+Ctrl+F4 closes one while its windows stay open. The list on Windows+Tab
  has the windows of each of them. F3 changes the keys and says
  how many there can be; 1 turns it off. With one desktop nothing is different and
  nothing extra runs.
- **Minimized windows** stand along the bottom of the screen, each an icon with its
  name, as in Windows 3.1; a double click opens one again. If they do not all fit, a
  button at each end says how many more there are, "7 more", and turns to them.
  Windows+T goes there with the keyboard, and the arrow keys go through all of them.
  On a touch screen a screen reader reads each one under the finger, and a double tap
  opens it.

### Notifications and tray icons

- **The notification area** is a list, on Windows+B: every program that has put
  its icon there, by name.
- **Balloons** come up in the corner of the screen, and a screen reader reads
  them out. Several that come together take turns. The last twenty can be read
  again with Windows+N; F3 can have them cleared after some minutes.
  They have the sound that Windows is set to for notifications, and F3 can turn
  it off.
- **Warning or error**: where a program says that its balloon is one, it begins
  with that word, as in "Warning: Disk". Each kind has the picture of Windows for
  it, in the corner of the screen and in the list.
- **Toasts**, the newer kind of notification, come up the same way, with the
  name of the app that sent them, and are in the same list. This is for Windows
  10 version 1607 and later, where a program may read them. Windows 8 and 8.1
  show them to nobody but Explorer; Windows 7 and XP have only balloons.
- **The buttons of a toast** are under the list on Windows+N, such as Like or
  Snooze, with a box to type a reply in. The line in the list says how many
  buttons there are, and Tab goes to them. Some apps of the Microsoft Store take
  a click only from Explorer: theirs have no buttons here, and Enter opens the app.
- **The pictures of a toast** are told in words, after its text, if its program has a description
  of them: "Picture: Two cats on a sofa". A mere file name or number is left out.

### Keys that Windows keeps

Windows itself goes on answering Windows+L, which locks the computer, and
Ctrl+Shift+Esc for Task Manager. On our Windows 11, Windows+A still opens Quick
Settings as well, with volume, network and battery.

### Network and volume

**Wireless networks** have a list of their own: press Enter on the network in the
list on Windows+B. It says how strong each one is and whether it takes a password;
Enter joins one or leaves it, and the Forget button removes a password that Windows has kept. If you would rather
have Network Connections, or a menu with both, choose so on the Shell tab of F3.
The network on Windows+X opens the same.

**The volume** in that list opens the volume mixer, Sound in Control Panel, the mixer
in Settings of Windows 11, or a menu with all of them: choose on the Shell tab of F3.

### Settings and the apps of the Microsoft Store

Settings and these apps cannot open their windows by
themselves: Explorer does it for them. In its place PMShell uses a program of
Microsoft's, `ShellAppRuntime.exe`. Every Windows 11 has it, and so do Windows
10 1809 and 20H2 to 22H2 with the updates since the middle of 2022. We have run
it on Windows 11 only. Windows 8, 8.1 and other versions of Windows 10 do not
have it: there these apps need Explorer. What you may notice:

- It is started when you press Windows+I or open an app. If another program
  opens one, such as a browser or Explorer with a song for Media Player, PMShell
  sees that the app waits for a window and starts it then, so that takes a
  second or two.
- It has a desktop window of its own, so a screen reader may begin to say "Program
  Manager" and "Desktop 1" before it says "Settings". We
  tried to hide that window: then the app may open behind your other windows.
- A few seconds after you close the last app, PMShell ends it, and the other
  programs that Windows started along with it: `ShellAppRuntime.exe`,
  `StartMenuExperienceHost.exe`, `ShellExperienceHost.exe`,
  `ApplicationFrameHost.exe` and `TextInputHost.exe`. A minimized app keeps them.
- If you want an app to go on in the background after you close its window, check
  "Run Windows apps in the background" on the Shell tab of F3. PMShell then leaves
  these programs running, which takes some 130 MB. They still start only with the
  first app you open.
- `ShellHost.exe` goes on running, with some 20 to 30 MB. It does not come with
  the apps: Windows starts it when you sign in, and it shows Quick Settings.

### The startup sound

Turn it on and off where Windows has it: in Control
Panel, Sound, on the Sounds page, "Play Windows Startup sound". PMShell has no
setting of its own. The sign-in screen plays it, before any shell has started.
Only when Windows signs in by itself does it leave the sound to the shell, and
PMShell then asks Windows to play it, as Explorer would. It is heard once each
time the computer starts, not at every sign-in. On Windows XP it is the "Start Windows" sound
in the list of sounds, and Windows plays it whatever the shell is.

### The way back

Choose Explorer on F3 and sign out. If PMShell cannot start,
Explorer is the shell again at the next sign-in, because PMShell gives the
place back each time it starts and takes it again only once it is up. If you
ever have no shell at all, for example because `pmshell.exe` was moved or
deleted, press Ctrl+Shift+Esc for Task Manager, choose Run new task on its
File menu and type `explorer.exe`. To make that last, run these as well; the
last two give folders back to Explorer:

    reg delete "HKCU\Software\Microsoft\Windows NT\CurrentVersion\Winlogon" /v Shell /f
    reg delete HKCU\Software\Classes\Directory\shell\open /f
    reg delete HKCU\Software\Classes\Drive\shell\open /f

If PMShell itself was ended, type `pmshell` in the same place (Windows 7 and
later): it comes back as the shell. Restart PMShell on the Help menu does the
same while it runs.

### With a screen reader

Put a shortcut to it in your Startup group first. In our
test on Windows 7, NVDA did not start by itself without Explorer, although it
was set to. To start it by hand, press Ctrl+Alt+N: PMShell takes care of the keys
that shortcuts have of their own. Or press Windows+R and type `nvda`.

### What has been tried

PMShell has been the shell of a real Windows 11, and
of Windows 7 and Windows XP. On Windows 8 and 10 it uses the same setting, but
nobody has signed in with it there yet. Get to know it beside Explorer first.

## As administrator

Windows holds back a lot from ordinary programs, even when your account is an
administrator's. Check **Always run PMShell as administrator** on F3, and those
doors open. It is not required, and meant for power users: PMShell first tells you what
it means for the programs you start. Then Windows asks you once, right there. From then on the Task Scheduler of
Windows starts PMShell so at every sign-in, and no question comes up before your
screen reader is there. If that ever fails, PMShell starts without the rights and
tells you. What you gain:

- **No more questions.** What you start from PMShell has the rights too, and
  Windows does not ask each time.
- **File Manager can browse and change system folders without UAC prompts**, such as
  `C:\Windows` and `C:\Program Files`, or work right on drive C.
- **PMShell can be anywhere**, `C:\Windows\PMShell` for example, and new versions
  install there by themselves.
- **Your keys reach further.** Windows hides your keys from ordinary programs
  while one that runs as administrator is in front. The Windows key by itself works
  there as well then, and PMShell can close and minimize such programs.
- **Installers can finish.** Some leave a last step for the next sign-in that
  only an administrator can do. In place of Explorer, PMShell runs it then.

The other side of it: everything you start from PMShell is an administrator, your web
browser included, and a few programs do not like that. And keep PMShell in a folder
that only administrators can write to, or somebody could put something else in its
place. If User Account Control is off, or on Windows XP, an administrator has
all of this already.

Without it PMShell works as before. When one thing needs the rights, such as an
update in `C:\Windows`, Windows asks you for that one thing.

## New versions

PMShell asks GitHub for the list of its releases once a day, or as often as you
say on F3. It sends its name and version with the question, and nothing about
you. If there is a new version, a balloon says so. Click it, or choose Check for
a New Version on the Help menu, and PMShell asks whether to install it. In the
same window you can read in short what is new since the version you have. While it
comes, a bar shows how much is there, with the number on it.

About PMShell on the Help menu has the version, which Windows you have with its build, and how much memory
there is and PMShell uses now. A screen reader reads it as it opens. Ctrl+C copies it, for when you write to us.

It gets the same kind of zip as yours (32 bits, 64 bits or ARM), checks it against the
checksum GitHub gives, and replaces all files or none. The files from before
stay in the folder `pmshell-previous` until the new version has been up for a
minute and a half. If it does not start, or in place of Explorer crashes twice in a
short time, the version before comes back by itself. An update that is cut off, by
a power failure say, is undone at the next start.

Windows 2000, XP and Vista cannot make the secure connection that GitHub asks for. There
you get the zip with a web browser, as before.

## Settings

F3 has them all, on five tabs. They are kept in a text file, `%APPDATA%\PMShell\pmshell.ini`.

The registry is written to only for what Windows itself has to know, and only for your account unless you
choose PMShell for all users:

- that PMShell is the shell;
- while it is, that folders open in File Manager, and archives such as .zip in a window of Explorer;
- what the name `pmshell` stands for in the Run dialog, and PMShell's folder in your PATH, so that `pmshell` can be
  typed in a command prompt too.

All of it goes when you choose Explorer again. In place of Explorer PMShell also leaves the mark that Explorer leaves when the
startup programs have been started, so that nothing starts them twice; Windows forgets it when you sign out.

## Keys

The same list is in the program, on Shift+F1.

### In a group

| Key | What it does |
|---|---|
| Arrow keys, or a letter | Choose an item |
| Enter | Start the item |
| Ctrl+Shift+Enter | Start it as administrator |
| Shift+Enter | Start it minimized |
| Alt+Enter | Properties of the item |
| F7 | Move the item to another group |
| F8 | Copy the item to another group |
| F2 | Give the item another name |
| Delete | Delete the item, to the Recycle Bin, after asking |
| Shift+Delete | Delete the item for good, after asking |
| Ctrl+Up, Ctrl+Down, or Ctrl+Left, Ctrl+Right | Move the item a place forward or back, in an order of your own. "Sort This Group" on the Window menu goes back to the order by name, or has those you open most often first |
| Applications key, Shift+F10 | Menu of the item |

In a group with no items, F2, Alt+Enter, Delete and Shift+Delete are for the group itself.

The workspace shows the first ten groups, the same as the Window menu
(Alt+W). F3 sets how many, and whether they are in order of name, those you
open most often first, or in your own order. "Manage groups" (F6) has every
one, and that is where you make an order of your own. A group
that is not among the first is shown while it is open or you are on it.

### Groups

| Key | What it does |
|---|---|
| F6 | The list of all groups, each marked current, open or minimized; Enter opens the one you choose. The Move Up and Move Down buttons, or Ctrl+Up and Ctrl+Down, put the groups in an order of your own; the Sort button goes back to that by name, or to those you open most often first. OK or Apply keeps the new order, and Cancel leaves the groups as they were. F2 or the Rename button gives the chosen group another name; Delete or the Delete button deletes it, and Shift+Delete deletes it for good |
| Ctrl+F2 | Give the group you are in another name |
| Tab, Shift+Tab | From the group to the "Manage groups" button, to the actions, to the Find box, and back. On the actions the arrow keys go from button to button, and Enter or Space presses: the tray icons, the notifications, the Task List, Show Desktop, or the little house that goes back to the Main group. Beside Explorer there are only the Desktop and the house |
| Ctrl+Tab, Ctrl+Shift+Tab | Between the windows that are open, first to the one you were in before. With no other open: to the names of the minimized groups. If F3 says that groups take each other's place, the same as Ctrl+F6 and Shift+F6 |
| Ctrl+F6 | To the list of the next group, open or not, in the order of F6. A minimized group is open only while you are on it |
| Shift+F6, Ctrl+Shift+F6 | To the list of the previous group |
| Arrow keys, Home, End or a letter, on a minimized group | Go to another of the minimized groups shown. Groups that are open are passed over |
| Enter on a minimized group | Open it |
| F2 or Alt+Enter on a minimized group | Give it another name. Main, Startup and the groups Windows names itself, such as Accessories, keep theirs |
| Delete on a minimized group | Delete it and what is in it, to the Recycle Bin, after asking. If other users share it, the question says so |
| Ctrl+1 to Ctrl+9, Ctrl+0 | Go to another workspace; 1 is Home, with every group. For those who have turned workspaces on in F3. The Workspace menu makes one, and says which groups it shows. In one with a name, Delete takes a group out of it and deletes nothing |
| Shift+Delete on a minimized group | The same, but for good: it does not go to the Recycle Bin |
| Applications key, Shift+F10 on a minimized group | Menu of the group |
| Ctrl+F4, Ctrl+W | Put the group away as an icon, and go back to the window you were in before. With no other open, you are on the icon |
| Alt+W | The Window menu, with the groups that the workspace shows at its end |
| Shift+F5 | Cascade |
| Shift+F4 | Tile |

### Everywhere in PMShell

| Key | What it does |
|---|---|
| Ctrl+F | Go to the search box. It finds programs in all groups, and the settings of Windows by their names and by other words for them; F3 can leave it at programs. The best match is shown and spoken as you type, and Enter starts it, a setting only if no program fits; Ctrl+Shift+Enter as administrator. Tab or Down Arrow goes to all the results: the programs, then a line such as "Settings (12)" and the best settings. Enter on that line lists all the settings that fit. Escape goes back from there, and then leaves the results |
| Ctrl+N | New program item |
| Ctrl+V | Paste as Program Items: the files copied in File Manager or Explorer become items of the group; the files stay as they are |
| Ctrl+Shift+N | New program group |
| Ctrl+R | Run a command |
| Ctrl+E | File Manager, in the folder you were in last |
| F3 | Settings, and what starts when you sign in. Ctrl+Tab goes to the next tab, Ctrl+Shift+Tab to the one before |
| F5 | Read everything again. Changes in the Start Menu and on the Desktop come by themselves; this is for the rest, such as a new app of the Microsoft Store |
| F1 | Help topics. On a command of a menu: the topic about it |
| Shift+F1 | The list of keys |
| Alt+F4 | Exit; in place of Explorer, Exit Windows |

### In every program, when PMShell is in place of Explorer

| Key | What it does |
|---|---|
| Alt+Tab, Alt+Shift+Tab | From Windows 11 24H2 on, or if you choose so on F3: the list of open windows, also without PMShell in it. The arrow keys, Home and End work in it too. Let Alt go to switch; Escape leaves you where you were |
| Windows+Tab, Ctrl+Esc, Ctrl+Alt+Tab | The list of open windows, in any version of Windows. It stays until Enter or Escape. Delete closes the window you are on. One that blinks on Explorer's taskbar has "wants attention" after its name. With more than one desktop it begins with a list of them: arrow keys go through it, Enter lists the windows of that one, and Tab goes on to the windows and to the button New desktop (Alt+W), which makes one more lists |
| Windows+Ctrl+D | A new desktop, and you are on it. The windows that are open stay on the one before. Before Windows 10 it is Windows+Ctrl+Alt+F3 |
| Windows+Ctrl+Left Arrow, Windows+Ctrl+Right Arrow | With more than one desktop: to the one before or after. It goes round. Before Windows 10 these are with Alt as well; F3 changes that, also to Shift instead of Alt, or turns the keys off |
| Windows+Ctrl+F4 | Close this desktop. Its windows stay open and join those of the one before. Before Windows 10 it is with Alt as well |
| Windows+B | The tray icons, of programs that run in the background. Enter clicks, Ctrl+Enter double clicks, the Applications key opens the icon's menu. After them come the touch keyboard, on a computer with a touch screen, the volume, the network, the battery and, last of all, the clock: Enter opens the mixer, the network settings, the power options, the date and time; the Applications key on the volume opens Sound in Control Panel. F3 has other choices for the volume and the network |
| Windows+N | The last notifications; one that comes while the list is open is added. Enter does what a click on the notification would have done, or opens the app it is from. Tab goes to its buttons, if it has any, and to the box for a reply, where Enter sends it |
| Windows+T | The minimized windows along the bottom of the screen; once more goes to the next one. Arrow keys, Home, End or a letter go through all of them, Enter opens one, Escape goes back to where you were |
| Windows+1 to Windows+9, Windows+0 | The program you gave the number to: choose it in its group, then Number Key on the File menu. It starts, or if it is open, you go to its window, also on another desktop. Once more goes to its next window, or minimizes the only one. With Shift it is started again |
| Windows+R | Run a command |
| Windows+E | File Manager, at your drives: the arrow keys go through them and Enter opens one. On F3 you can choose another place for it to start, or Explorer. If a File Manager is open there already, you go to it |
| Windows+I | Settings, on Windows 11 and an up-to-date Windows 10; the Control Panel where Settings cannot open. The first time takes a moment longer |
| Windows+X | From Windows 8 on: the menu of Windows tools you know from Explorer, with the same letters: Device Manager, Terminal, Task Manager and so on, and U for shut down or sign out. File Explorer opens the same as Windows+E, Search and Desktop go to the Find box and the Desktop window |
| Windows+P | From Windows 7 on: which screens to use, with a projector or a second one: this one, the same on both, both as one, or only the second. Once more goes to the next choice, Enter does it |
| Windows+S, Windows+F, Windows+Q | To the Find box, from any program |
| Windows+Pause | About this computer: the version of Windows, the processor, the memory |
| Windows+Period, Windows+Semicolon | Emoji, symbols and pictures, for the program you are in. The arrows go through them and Enter puts one in. Tried on Windows 11 version 24H2 and later; the first time takes some seconds |
| Windows+V | The last things you copied, to choose one of them. Windows keeps them only after you turn that on in Settings; if it is off, PMShell says so and opens the page |
| Windows+H | Dictation: you speak, and Windows writes it where you are typing. Once more stops it. On Windows 11 without Explorer it is Windows' own dictation, which has to be allowed in Settings once; PMShell tells you and opens the page. Where that is missing, Voice Access or Windows Speech Recognition starts, from Windows Vista on |
| Windows+Space | The next keyboard language, in the program you are in |
| Windows+M | To PMShell, from any program |
| Windows+D | To the Desktop, from any program. Once more: back to where you were |
| Volume Up, Volume Down, Mute | The volume of the computer. A small box shows the new level for two seconds, and a screen reader says it: "Volume, 52%", then only the number while the box is there |
| Play, Next, Previous, Stop | For the program that plays something. From Windows 10 1809 on PMShell passes these on; before that the players listen for them by themselves |
| Browser, Mail, Music, My Computer, Calculator, Search | On keyboards that have such keys: the program you use for it, File Manager, or the Find box |
| The key of a shortcut | The one its properties show, such as Ctrl+Alt+N for NVDA: for every shortcut in the Start Menu and on the Desktop |
| The Windows key by itself | What you choose in the settings (F3): nothing, as it is at first; the programs of the group you opened last, also when the Desktop is open now; or the Find box. Pressed once more, it goes back to the program you were in; if you were in PMShell already, it goes from the Find box to the programs. The settings tell you if another program, such as Open-Shell, has the key |

### In File Manager

Shift+F1 in File Manager lists all of them.

| Key | What it does |
|---|---|
| Tab, Shift+Tab | Between the tree, the files and the drives |
| Enter | Open |
| Alt+Up Arrow | The folder above |
| Backspace or Alt+Left Arrow, Alt+Right Arrow | Back to the folder you were in before, and forward again; each window has its own |
| F4, Alt+D, Ctrl+L | The address bar |
| Ctrl+G | Go to a folder by a part of its name |
| Ctrl+F | Search for files |
| Ctrl+2 | Two folders side by side; a second time, back to one |
| Ctrl+1 | Back to one folder |
| F6, Shift+F6 | From pane to pane, as with Tab; with two folders side by side, through the tree and the files of both |
| F8, F7 | Copy, move; with two folders side by side, into the other one |
| Ctrl+C, Ctrl+X, Ctrl+V | Copy, cut, paste |
| Shift+F8 | Select one by one with Space; Shift+F8 or Escape ends it |
| F2 | Rename |
| Delete, Shift+Delete | To the Recycle Bin, for good |
| Ctrl+Shift+N | New folder |
| Right Arrow, Left Arrow, in the files | The next column of the details, the one before |
| Ctrl+Shift+Enter | The folder in a new window |
| Ctrl+Tab, Ctrl+W | The next window, close this one |
| Ctrl+Shift+K | The Network window, with computers, devices without a drive letter and servers; in it, Ctrl+J shows what goes to or from them, and Alt+Enter the properties |
| F3 | Settings of File Manager |

## Building

PMShell needs no library beyond what Windows itself provides, and it is
linked without the C runtime library. (File Manager has the runtime linked in.) It calls nothing newer than Windows
XP offers. The 32-bit version has a stand-in for what Windows 2000 lacks of that, in `src/win2000.c`
and `src/names2000.c`. So far it has been run on Windows 2000 with Service Pack 4, XP, 7, 10 and 11.

With Microsoft's compiler, from a Developer Command Prompt:

    build.cmd

For Windows on ARM, run `vcvarsarm64.bat` first, or `vcvarsamd64_arm64.bat` on another computer.
`.github/workflows/arm64.yml` builds it on a computer with ARM and runs all tests there.

With GCC for Windows (MinGW-w64, for example w64devkit), 64-bit or 32-bit:

    make

Both put `pmshell.exe`, `winfile.exe`, `pmshell.chm` and `winfile.chm` in the `build` folder.
Keep the four together: PMShell looks for File Manager and the help beside
itself. The help is kept built in `help` and `winfile/help`, beside its topics; `make help` builds
both again with `chmcmd` of [Free Pascal](https://www.freepascal.org/).

## Tests

    build.cmd test
    make test

Either builds one plain C program and runs it: more than 480 tests of PMShell's logic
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
| `model.c` | Groups and items as plain data |
| `settings.c` | The settings file |
| `sysint.c` | Every place PMShell reaches outside itself: message boxes, starting programs, file operations, leaving Windows |
| `a11y.c` | What a screen reader needs from a plain list |
| `safename.c` | Names from a server or an old group file, as names of files |
| `percentbar.c` | A progress bar with the number on it, readable on the filled and on the empty part; File Manager uses it too |
| `whichwindows.c` | Which Windows this is: its name, its true version, the processor |
| `parcel.c` | Hands memory from a thread to a window without trusting what a message says |
| `util.c` | Memory, strings, paths, windows, message boxes |
| `xml.c` | Reads XML with the reader of Windows |
| `win2000.c` | What Windows 2000 does not have; in the 32-bit version, and File Manager uses it too |
| `names2000.c` | The names for screen readers on Windows 2000, which has no service for them |
| `nocrt.c` | The few routines a compiler needs when there is no C runtime |
| `lang\en-US.rc` | Every word the program shows |

`src\window`: the main window, and what is on it.

| File | What it does |
|---|---|
| `frame.c` | The main window and where every command arrives |
| `wayback.c` | Back to the program in which Windows+D or the Windows key was pressed |
| `backdrop.c` | What is behind the group windows: a plain colour, a pattern or a picture |
| `picturefile.c` | Reads a picture of the user's own, BMP or JPEG |
| `colors.c` | Text that can be read on any colour, and whether Windows is set to high contrast |
| `gradient.c` | Fills a part of a window with a colour that turns into another |
| `flatbutton.c` | A button that looks like one of a toolbar: Groups, beside the actions |
| `buttonpic.c` | A small picture on a button |
| `stockicon.c` | Windows' own pictures, such as that of a warning, in the size that is needed |
| `toolbar.c` | The bar under the menu, and the Tab key round the window |
| `actions.c` | The "Actions" toolbar: tray icons, notifications, Task List, Show Desktop, back to Main |
| `dpi.c` | Sizes for the screen the window is on, if the screens are scaled differently |
| `iconrow.c` | A row of icons with their names, for the minimized groups and the minimized windows |
| `clock.c` | The clock at the end of the bar |

`src\groups`: the groups and what is in them.

| File | What it does |
|---|---|
| `workspace.c` | All the group windows together |
| `workspaces.c` | Workspaces with a name, each with some of the groups |
| `group.c` | One group window and its list |
| `groupops.c` | The commands that act on a group: new, another name, delete |
| `grouporder.c` | Which groups come first: on F6, on the Window menu and in the workspace |
| `icons.c` | The minimized groups: which are shown in the row at the bottom, and the keys that go through them |
| `groupicon.c` | The picture of a group, and choosing another |
| `photoicon.c` | Makes an icon of a photo, and keeps it beside the settings |
| `groupcolor.c` | The colour behind the items of a group |
| `itemicons.c` | The pictures of the items, in the size chosen on F3 |
| `itemops.c` | The commands that act on an item |
| `itemorder.c` | Which item comes first in a group |
| `pasteitems.c` | Files that were copied, or dragged onto a group, become items |
| `twins.c` | Whether a group has an item for a program, or with a key, already |
| `shortcut.c` | Reading and writing shortcut files |
| `deskmenu.c` | Has File Manager show the menu of the empty spot of the desktop |
| `drag.c` | Drags an item from one group to another with the mouse |
| `search.c` | The search box, and going to its results |
| `startmenu.c` | Reading and writing the Start Menu |
| `desktop.c` | The Desktop as a window beside the groups, and Windows+D |
| `places.c` | What is on the desktop without being a file there: your own folder, the Recycle Bin, This PC |
| `diskwatch.c` | Waits for something in the Start Menu or on the Desktop to change |
| `follow.c` | Shows it in the groups, without disturbing the user |

`src\find`: what the search box finds.

| File | What it does |
|---|---|
| `results.c` | What fits, in order: programs, settings, and the lines between them |
| `resultlist.c` | The list in the window of the results |
| `setfind.c` | Has the settings of Windows read when they are wanted, and opens one |
| `setlist.c` | The settings as a list that can be searched |
| `setclassic.c` | Reads those of the Control Panel |
| `setmodern.c` | Reads those of Windows 10 and 11 |

`src\exchange`: program groups of the old Program Managers.

| File | What it does |
|---|---|
| `grouprec.c` | A group in memory, in no particular format |
| `grpread.c` | Reads the .GRP files of Windows 3.1, and the groups of Windows NT |
| `groupsource.c` | Finds the old groups in files, and in a PROGMAN.INI |
| `groupreg.c` | Reads the groups of Windows NT out of the registry |
| `regtext.c` | Takes them out of a .reg file |
| `groupfolder.c` | Groups as folders of shortcuts, in and out |
| `grpwrite.c` | Writes groups as the old Program Managers have them |
| `oldicon.c` | Pictures of programs in 16 colors, for Windows NT |
| `exportplan.c` | What an export will do, and does |
| `exportwiz.c` | The pages of the Program Group Export Wizard |
| `importplan.c` | What an import will do, and does |
| `importwiz.c` | The pages of the Program Group Import Wizard |
| `groupin.c` | Makes a group of the Start Menu of one, and finds out which items would start |

`src\dialogs`: dialogs, and the help.

| File | What it does |
|---|---|
| `dialogs.c` | The small dialogs |
| `newitemdlg.c` | New Program Item |
| `workspacedlg.c` | Which groups a workspace shows, and their order |
| `settingsdlg.c` | The Settings dialog |
| `colordlg.c` | Choosing a colour: a list of colours with names, and the dialog of Windows |
| `tabs.c` | A row of tabs in a dialog |
| `placedlg.c` | Asks for a folder that everybody can open |
| `traydlg.c` | The lists on Windows+B and Windows+N |
| `editkeys.c` | Ctrl+A in every edit field; File Manager uses it too |
| `textdlg.c` | A longer text to read line by line: the list of keys, what is new in a version; File Manager uses it too |
| `wizard.c` | What the pages of a wizard share |
| `aboutdlg.c` | About PMShell |
| `linelist.c` | The list in them: lines that come and go while it is open |
| `notebox.c` | The buttons of the chosen notification, and the box for a reply |
| `screensdlg.c` | The list on Windows+P |
| `numberdlg.c` | The list of Windows+1 to Windows+0 and their programs |
| `wifidlg.c` | The list of wireless networks |
| `rundlg.c` | The Run dialog of Windows |
| `exitwin.c` | The Exit Windows dialog |
| `exitbuttons.c` | The same with a button for each choice |
| `exitpic.c` | Draws the pictures on them, and the flag |
| `help.c` | The help file on F1, and the list of keys |
| `viewer.c` | Shows a help file in the viewer of Windows; File Manager uses it too |

`src\keys`: keys that work in every program.

| File | What it does |
|---|---|
| `hotkeys.c` | The keys that work in every program |
| `winkey.c` | The Windows key by itself |
| `winx.c` | The menu on Windows+X |
| `shortcutkeys.c` | The keys that shortcuts have of their own |
| `numberkeys.c` | Windows+1 to Windows+0 |
| `launchkeys.c` | The keys of some keyboards that start a program |
| `mediakeys.c` | The keys for volume, play and skip |
| `language.c` | Windows+Space: the next keyboard language |
| `inputpanel.c` | Windows+Period, Windows+V and the touch keyboard |
| `dictation.c` | Windows+H: dictation |

`src\tray`: what is told by the notification area and the status lines, and the volume.

| File | What it does |
|---|---|
| `tray.c` | The notification area: where programs send their icons |
| `notify.c` | Balloons, and the last ones there were |
| `toast.c` | Finds out when a toast has come, the newer kind of notification |
| `toastdb.c` | Reads the toasts from the database Windows keeps them in |
| `toastxml.c` | What is in a toast: its text, its buttons, a box to type in |
| `toastact.c` | Tells a program that its toast, or a button on it, was clicked |
| `wifi.c` | Finding, joining and leaving wireless networks |
| `status.c` | The volume, the network, the battery and the clock, in words |
| `statuspic.c` | The pictures beside them |
| `network.c` | Whether there is a network, and its name |
| `drives.c` | Drives that are plugged in and out: the notification, and safe removal |
| `volume.c` | How loud the computer is, and the steps of the volume keys |
| `volumebox.c` | The small box that shows it |
| `media.c` | Tells the program that plays something to pause or skip |
| `screens.c` | Which screens Windows uses, for Windows+P |

`src\apps`: apps of the Microsoft Store.

| File | What it does |
|---|---|
| `apps.c` | The Windows Apps group: the apps of the Microsoft Store |
| `appfiles.c` | Which files and addresses such an app opens |
| `appprops.c` | What Windows knows of a program: its name, and who is told of a click on its toasts |
| `manifest.c` | The same, from the manifest of a packaged app |
| `appwindows.c` | Which program an open window is of |
| `apphost.c` | Settings and Store apps without Explorer: the program of Microsoft's that hosts them |
| `standin.c` | Stands in for a folder window of Explorer's, for "Show in folder" |
| `frontpass.c` | Lets what is being opened come to the front, also if a key is pressed meanwhile; File Manager uses it too |
| `appwait.c` | Finds apps that another program has opened and that wait for a window |
| `appwatch.c` | Starts that program for them, and ends it when no app is open any more |
| `winrt.c` | Calling the Windows Runtime, the newer part of Windows, from plain C |

`src\shell`: in place of Explorer.

| File | What it does |
|---|---|
| `shell.c` | PMShell in place of Explorer |
| `shellplace.c` | Windows XP: keeps Explorer from becoming the shell beside PMShell |
| `rights.c` | What this account may do on the computer, and starting PMShell with the rights of an administrator |
| `adminstart.c` | Always running as administrator |
| `admintask.c` | The task of Windows that starts PMShell so without a question |
| `adminjob.c` | The few things that take those rights: an update, going back from one, and the shell for all users |
| `allusers.c` | What the registry holds about the shell of the other accounts |
| `place.c` | The folder PMShell is in, and copying it to one that everybody can open |
| `logon.c` | What starts when the user signs in |
| `logonreg.c` | What the registry holds about signing in |
| `startup.c` | Starting the programs that start with Windows |
| `waitingupdates.c` | Updates of Windows that wait for a shut down, and the shut down that installs them |
| `aliassound.c` | Plays the sound Windows is set to for an event, such as a notification |
| `startsound.c` | The sound of Windows starting, when it is left to the shell |
| `folderlist.c` | Windows 7 and older: the list of folder windows, for "Show in folder" |
| `comcaller.c` | Which program is calling, when another one uses an object of ours |
| `explorerwin.c` | A file that Explorer was told to show opens in File Manager |
| `openreg.c` | What the registry holds about finding our programs: folders, archives such as .zip, and the name `pmshell`; and whether Explorer opens its windows in a program of their own |
| `pathvar.c` | PMShell's folder in PATH, so that `pmshell` can be typed anywhere |
| `foldertalk.c` | Windows XP: opens folders in Explorer when other programs ask the shell for it |
| `environ.c` | PATH and the like, for the programs that are started after a change |
| `crash.c` | A PMShell that crashes in place of Explorer starts the next one |
| `switcher.c` | The list of open windows, Alt+Tab |
| `tasks.c` | Which windows belong in that list |
| `arrange.c` | Cascades and tiles them |
| `desks.c` | More than one desktop |
| `minimized.c` | The minimized windows along the bottom of the screen |
| `attention.c` | Which of them want attention |

`src\update`: looking for a new version, and installing it.

| File | What it does |
|---|---|
| `update.c` | When to look, what the user is told and asked |
| `release.c` | Which release is the newest one for this computer |
| `install.c` | Puts the new files in the place of the old ones, and back |
| `handover.c` | Starts the new version, and waits until it is up |
| `web.c` | Gets a file for the updater, over a secure connection only |
| `http.c` | Gets a page or a file from a web server; File Manager uses it too |
| `json.c` | Reads what GitHub answers |
| `unzip.c` | Takes the files out of the zip |
| `sha256.c` | The checksum of the zip |

## Not done yet

- In place of Explorer: showing the pictures of toasts, and some of Explorer's Windows
  key combinations.
- Installers from the time of Windows 3.1 that ask Program Manager itself for a
  group (DDE) get no answer.
- The dialogs of File Manager have not been gone through with a screen reader,
  and what it tells one is in English only.

## Where it comes from

PMShell is a fork of [Program Manager II](https://github.com/Vortesys/Program-Manager-II)
by Vortesys (Brady McDermott), under the MIT License. The icons, the way to
the system's Run dialog and the starting point of the frame and its menus are
from there; the rest was written anew for this fork.

File Manager, in `winfile`, is Microsoft's own, released under the MIT License, in the version [kept up
by Hermann Schinagl](https://github.com/schinagl/winfile). Added here are the few lines that call these files of ours, three small corrections for GCC, a `Makefile` and the tests:

| File | What it does |
|---|---|
| `wfa11y.c` | The names a screen reader gets |
| `wfaddress.c` | The address bar |
| `wfapps.c` | Hands PMShell the files that a Store app opens |
| `wfdeskmenu.c` | The menu of the empty spot of the desktop, for PMShell |
| `wfback.c` | The folders each window was in before |
| `wfbook.c` | Shows the help and the keys |
| `wfcolumns.c` | The columns of the details and their order |
| `wfenlarge.c` | Makes small pictures larger and keeps their shape |
| `wfgotoset.c` | The drives for Go To |
| `wfheads.c` | The headings above the files |
| `wfinks.c` | The colours of the names |
| `wflabels.c` | Reads the labels of the drives |
| `wflink.c` | Shortcuts to folders |
| `wfmark.c` | Shift+F8, Ctrl+Space, and opening several files |
| `wfmenu.c` | The Windows menu of a file |
| `wfonce.c` | One window for one place |
| `wfopenwith.c` | The programs in Open With |
| `wfpair.c` | Two folders side by side |
| `wfpictures.c` | The pictures of drives, folders and files on a scaled screen |
| `wfrecycle.c` | Has Delete use the Recycle Bin |
| `wfshow.c` | "Show in folder" of other programs |
| `wfsort.c` | Remembers the order of each folder, and puts files first |
| `wfsplit.c` | The slider for the width of the tree |
| `wftoolpics.c` | The pictures of the toolbar on a scaled screen |
| `wfup.c` | Alt+Up Arrow and Backspace |
| `wfxp.c` | Lets it start on Windows XP |

The Network window, and servers:

| File | What it does |
|---|---|
| `wfnetwork.c` | The Network window |
| `wfnetfind.c` | Finds the computers for it |
| `wfnetcast.c` | Asks everybody on the network |
| `wfnetupnp.c` | Finds media servers, receivers and other UPnP devices |
| `wfnetdevice.c` | Folders of devices without a drive letter |
| `wfnetdeviceput.c` | Puts files and folders on them |
| `wfnetshare.c` | Reads their shared folders |
| `wfnetdrive.c` | The drives you have mapped |
| `wfnetplace.c` | The places you add |
| `wfnetweb.c` | Folders on web servers |
| `wfnetindex.c` | Reads their "Index of" pages |
| `wfnetdav.c` | Reads folders by WebDAV |
| `wfnetftp.c` | FTP servers |
| `wfnetftplist.c` | Reads their lists |
| `wfnetline.c` | The connection to them, encrypted if they can |
| `wfnettrust.c` | Looks at their certificates |
| `wfnetsave.c` | Saves files and folders from them |
| `wfnetfetch.c` | Finds all that is in those folders |
| `wfnetlocal.c` | The folder of this PC beside that of the server |
| `wfnetmenu.c` | The menu for a line |
| `wfnetview.c` | Opens a copy of a file with a program |
| `wfnetsend.c` | Uploads files and folders |
| `wfnettree.c` | Finds all that is in those folders |
| `wfnetdavput.c` | Puts them on a server by WebDAV |
| `wfnetclip.c` | Copy and paste between servers and File Manager |
| `wfnetprogress.c` | Runs one transfer, and can pause and stop it |
| `wfnetqueue.c` | Lets them go one after the other |
| `wfnetjobs.c` | The Transfers window |
| `wfneticon.c` | The icon beside the clock for it |
| `wfnetspeed.c` | How fast, and how long still |
| `wfnetfile.c` | Asks for the files |
| `wfnetwho.c` | Asks for name and password |
| `wfnetvault.c` | Does so on Windows 2000 |

The keys and the behaviour follow the Program Manager of Windows NT. No code
was taken from it.

### Projects we learned from

Little of what a shell has to do for Windows is written down by Microsoft. Many
people worked it out before us and put their work on GitHub, and PMShell would
not run as it does without them. These were read for research and ideas; no
code was lifted from any of them:

- [Cairo Desktop](https://github.com/cairoshell/cairoshell) and its library
  [ManagedShell](https://github.com/cairoshell/ManagedShell): a whole desktop in
  place of Explorer, and what Windows and its programs expect of one.
- [explorer7](https://github.com/world-windows-federation/explorer7): Windows 7's
  Explorer on today's Windows, and how modern apps can run without the modern
  Explorer.
- [ExplorerPatcher](https://github.com/valinet/ExplorerPatcher): an Alt+Tab that
  is a plain list, which a screen reader can read.
- [wexplorer-rs](https://github.com/sha3shaboon/wexplorer-rs) and
  [u5shell](https://github.com/URAKOLOUY5/u5shell): Windows 11 24H2 and later
  with no Explorer at all.
- [Open-Shell](https://github.com/Open-Shell/Open-Shell-Menu): the Start menu of
  Windows 7 and older on today's Windows. It is accessibility friendly: its menus
  tell a screen reader what they hold, and in September 2026 it got
  [better still](https://github.com/Open-Shell/Open-Shell-Menu/pull/2518) with screen readers,
  the keyboard and high contrast. It showed us that a shell has to offer Update and shut down,
  and how a search finds the settings of Windows.
- [Files](https://github.com/files-community/Files): how a program that wants to show a
  file in its folder is told that the folder is open.
- [Arke](https://github.com/Koimsurai/Arke): a file manager for Windows 11; going through
  the details of a file column by column.
- [rustyfiles](https://github.com/gelenmedya/rustyfiles): a file manager that can
  be the shell; much about Store apps without Explorer, about the volume keys, and
  how to ask for the emoji and the clipboard panel.
- [RetroBar](https://github.com/dremin/Retrobar): the old taskbar, on ManagedShell;
  which Windows keys Explorer answers.
- [nickel](https://github.com/shortontech/nickel): a desktop for Windows
  and Linux that opens Store apps without Explorer, by services of its own.
- [Heirloom](https://github.com/brianluft/heirloom): Program Manager and File Manager for
  today's Windows, the second from Microsoft's code as ours is; zip archives made and
  unpacked from its menu.
- [ReProgman](https://github.com/mayuki/ReProgman): the Program Manager of Windows 3.1 for
  Windows 11 and the Mac, true to the look of the old one.
- [WinXShell](https://github.com/slorelee/PExplorer), from the Explorer of ReactOS: a shell for
  Windows PE, the small Windows that installs and repairs the big one.
- [Winlestia](https://github.com/lilidoxdev/winlestia): a new face for Windows 11, with a page
  that lists every one of its keys.
- [Program Manager by bhuebschen](https://github.com/bhuebschen/Program-Manager):
  the Start Menu's folders as groups.

Thank you to everyone who worked on them.

## License

MIT. See `LICENSE.txt`, and `winfile\LICENSE` for File Manager.
