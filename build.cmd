@echo off
rem Builds PMShell and its File Manager with Microsoft's compiler. Run it
rem from a Developer Command Prompt, or after vcvars64.bat.
rem
rem   build.cmd                 builds build\pmshell.exe and build\winfile.exe
rem   build.cmd FOLDER          builds into another folder
rem   build.cmd test            builds the tests and runs them
rem   build.cmd test FOLDER     lets the tests work in a folder of your choosing
rem
rem PMShell is linked without the C runtime library, so the one file is
rem all there is: nothing to install beside it. The tests are linked with
rem it; they write only inside a folder of their own, which they make in
rem the work folder and remove when they are done.

setlocal
set ROOT=%~dp0
set SRC=%ROOT%src
set OUT=%ROOT%build
set LIBS=kernel32.lib user32.lib gdi32.lib advapi32.lib shell32.lib shlwapi.lib comctl32.lib comdlg32.lib ole32.lib oleaut32.lib oleacc.lib uuid.lib

rem For ARM the compiler would leave the interlocked functions to its runtime,
rem which is not linked. chkstk.obj is the one piece of it that is needed.
set ARM=
if /i "%VSCMD_ARG_TGT_ARCH%"=="arm64" set ARM=/forceInterlockedFunctions-
if /i "%VSCMD_ARG_TGT_ARCH%"=="arm64" set LIBS=%LIBS% chkstk.obj

rem The folders of src are for people: no two files have the same name, and
rem each includes the others by name alone.
set INCLUDES=/I "%SRC%"
set FOLDERS=
for /d %%d in ("%SRC%\*") do if exist "%%d\*.c" call set INCLUDES=%%INCLUDES%% /I "%%d"
for /d %%d in ("%SRC%\*") do if exist "%%d\*.c" call set FOLDERS=%%FOLDERS%% "%%d\*.c"

if /i "%~1"=="test" goto tests
if not "%~1"=="" set OUT=%~f1

if not exist "%OUT%" mkdir "%OUT%"
pushd "%OUT%"

rc /nologo /i "%SRC%" /fo pmshell.res "%SRC%\pmshell.rc"
if errorlevel 1 goto failed

cl /nologo /W4 /WX /O1 %ARM% /GS- /Zl /MP /DUNICODE /D_UNICODE %INCLUDES% /Fepmshell.exe ^
    "%SRC%\*.c" %FOLDERS% pmshell.res ^
    /link /NODEFAULTLIB /ENTRY:PMShellEntry /SUBSYSTEM:WINDOWS ^
    /INCREMENTAL:NO /OPT:REF /OPT:ICF /MANIFEST:NO %LIBS%
if errorlevel 1 goto failed

popd
echo Built %OUT%\pmshell.exe

rem The help file is kept built; the Makefile says how it is made.
copy /y "%ROOT%winfile\help\winfile.chm" "%OUT%" >nul
if errorlevel 1 goto stopped
copy /y "%ROOT%help\pmshell.chm" "%OUT%" >nul
if errorlevel 1 goto stopped

call :winfile
if errorlevel 1 goto stopped
exit /b 0

:tests
set WORK=%OUT%
if not "%~2"=="" set WORK=%~f2
if not exist "%WORK%" mkdir "%WORK%"
if not exist "%OUT%\tests" mkdir "%OUT%\tests"
pushd "%OUT%\tests"

rem PMShell's own modules, without its entry point and its stand-in runtime.
set TEST_SRC=%FOLDERS%
for %%f in ("%SRC%\*.c") do if /i not "%%~nxf"=="main.c" if /i not "%%~nxf"=="nocrt.c" call set TEST_SRC=%%TEST_SRC%% "%%f"

rc /nologo /i "%SRC%" /fo pmshell.res "%SRC%\pmshell.rc"
if errorlevel 1 goto failed

cl /nologo /W4 /WX /O1 /MP /utf-8 /DUNICODE /D_UNICODE %INCLUDES% /Fepmshell_tests.exe ^
    %TEST_SRC% "%ROOT%tests\*.c" pmshell.res ^
    /link /SUBSYSTEM:CONSOLE /INCREMENTAL:NO /MANIFEST:NO %LIBS% oleaut32.lib
if errorlevel 1 goto failed

rem File Manager's tests start the real program, so it is built first.
cl /nologo /W4 /WX /O1 /utf-8 /DUNICODE /D_UNICODE /Fewinfile_tests.exe ^
    "%ROOT%winfile\tests\test_winfile.c" "%ROOT%winfile\src\wfenlarge.c" ^
    /link /SUBSYSTEM:CONSOLE /INCREMENTAL:NO /MANIFEST:NO user32.lib gdi32.lib shell32.lib shlwapi.lib ole32.lib oleaut32.lib oleacc.lib uuid.lib ws2_32.lib
if errorlevel 1 goto failed

popd
call :winfile
if errorlevel 1 goto stopped

rem With NORUN set the tests are only built, to be run on another machine:
rem their dialogs can be heard here, though nobody sees them.
if not "%NORUN%"=="" exit /b 0

"%OUT%\tests\pmshell_tests.exe" --work "%WORK%"
if errorlevel 1 exit /b 1
"%OUT%\tests\winfile_tests.exe" --exe "%OUT%\winfile.exe" --work "%WORK%"
if errorlevel 1 exit /b 1
exit /b 0

:winfile
rem File Manager is Microsoft's own, with the C runtime linked in. Its code
rem is taken as it is, warnings and all; ours, the files named in WF_OURS, is not.
set WF_OURS=wfa11y wfaddress wfapps wfback wfbook wfcolumns wfdeskmenu wfenlarge wfgotoset wfheads wfinks wflabels wflink wfmark wfmenu wfneticon wfnetclip wfnetdav wfnetdavput wfnetdrive wfnetfetch wfnetfile wfnetfind wfnetftp wfnetftplist wfnetindex wfnetjobs wfnetline wfnetlocal wfnetmenu wfnetplace wfnetprogress wfnetqueue wfnetsave wfnetsend wfnetshare wfnetspeed wfnettree wfnettrust wfnetvault wfnetview wfnetweb wfnetwho wfnetwork wfonce wfopenwith wfpair wfpictures wfrecycle wfshow wfsort wfsplit wftoolpics wfup
set WF=%ROOT%winfile\src
set WFDEF=/DUNICODE /D_UNICODE /DLFN /DFASTMOVE /DUSELASTDOT /DMEMDOUBLE /DSTRSAFE_NO_DEPRECATE /DWINVER=0x0601 /D_WIN32_WINNT=0x0601
set WFLIBS=secur32.lib gdi32.lib user32.lib advapi32.lib oleaut32.lib ole32.lib shell32.lib shlwapi.lib comctl32.lib version.lib uuid.lib netapi32.lib mpr.lib ws2_32.lib crypt32.lib
set WF_SRC=
set WF_OUR_SRC="%ROOT%src\dialogs\viewer.c" "%ROOT%src\dialogs\textdlg.c" "%ROOT%src\dialogs\editkeys.c" "%ROOT%src\apps\frontpass.c" "%ROOT%src\apps\standin.c" "%ROOT%src\parcel.c" "%ROOT%src\percentbar.c" "%ROOT%src\safename.c" "%ROOT%src\update\http.c"
set WF_OUR_OBJ=viewer.obj textdlg.obj editkeys.obj frontpass.obj standin.obj parcel.obj percentbar.obj safename.obj http.obj
for %%n in (%WF_OURS%) do call set WF_OUR_SRC=%%WF_OUR_SRC%% "%WF%\%%n.c"&& call set WF_OUR_OBJ=%%WF_OUR_OBJ%% %%n.obj
for %%f in ("%WF%\*.c" "%WF%\*.cpp") do echo  %WF_OURS% | findstr /i /c:" %%~nf " >nul || call set WF_SRC=%%WF_SRC%% "%%f"

if not exist "%OUT%\winfile" mkdir "%OUT%\winfile"
pushd "%OUT%\winfile"

rc /nologo /i "%WF%" /fo res.res "%WF%\res.rc"
if errorlevel 1 goto winfilefailed

cl /nologo /c /W4 /WX /O1 /MT %WFDEF% %WF_OUR_SRC%
if errorlevel 1 goto winfilefailed

cl /nologo /w /O1 /MT /MP /EHsc %WFDEF% /Fe..\winfile.exe %WF_SRC% %WF_OUR_OBJ% res.res ^
    /link /SUBSYSTEM:WINDOWS /INCREMENTAL:NO /OPT:REF /OPT:ICF /MANIFEST:NO %WFLIBS%
if errorlevel 1 goto winfilefailed

popd
echo Built %OUT%\winfile.exe
exit /b 0

:winfilefailed
popd
exit /b 1

:failed
popd
:stopped
echo The build failed.
exit /b 1
