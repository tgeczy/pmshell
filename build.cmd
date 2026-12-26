@echo off
rem Builds PMShell with Microsoft's compiler. Run it from a Developer
rem Command Prompt, or after vcvars64.bat.
rem
rem   build.cmd                 builds build\pmshell.exe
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
set LIBS=kernel32.lib user32.lib gdi32.lib shell32.lib shlwapi.lib comctl32.lib comdlg32.lib ole32.lib oleacc.lib uuid.lib

if /i "%~1"=="test" goto tests
if not "%~1"=="" set OUT=%~f1

if not exist "%OUT%" mkdir "%OUT%"
pushd "%OUT%"

rc /nologo /i "%SRC%" /fo pmshell.res "%SRC%\pmshell.rc"
if errorlevel 1 goto failed

cl /nologo /W4 /WX /O1 /GS- /Zl /MP /DUNICODE /D_UNICODE /Fepmshell.exe ^
    "%SRC%\*.c" pmshell.res ^
    /link /NODEFAULTLIB /ENTRY:PMShellEntry /SUBSYSTEM:WINDOWS ^
    /INCREMENTAL:NO /OPT:REF /OPT:ICF /MANIFEST:NO %LIBS%
if errorlevel 1 goto failed

popd
echo Built %OUT%\pmshell.exe
exit /b 0

:tests
set WORK=%OUT%
if not "%~2"=="" set WORK=%~f2
if not exist "%WORK%" mkdir "%WORK%"
if not exist "%OUT%\tests" mkdir "%OUT%\tests"
pushd "%OUT%\tests"

rem PMShell's own modules, without its entry point and its stand-in runtime.
set TEST_SRC=
for %%f in ("%SRC%\*.c") do if /i not "%%~nxf"=="main.c" if /i not "%%~nxf"=="nocrt.c" call set TEST_SRC=%%TEST_SRC%% "%%f"

rc /nologo /i "%SRC%" /fo pmshell.res "%SRC%\pmshell.rc"
if errorlevel 1 goto failed

cl /nologo /W4 /WX /O1 /MP /utf-8 /DUNICODE /D_UNICODE /I "%SRC%" /Fepmshell_tests.exe ^
    %TEST_SRC% "%ROOT%tests\*.c" pmshell.res ^
    /link /SUBSYSTEM:CONSOLE /INCREMENTAL:NO /MANIFEST:NO %LIBS% oleaut32.lib
if errorlevel 1 goto failed

popd
"%OUT%\tests\pmshell_tests.exe" --work "%WORK%"
exit /b %errorlevel%

:failed
popd
echo The build failed.
exit /b 1
