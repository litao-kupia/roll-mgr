@echo off
rem Build and package Roll Manager on Windows with Qt 5.4 (MinGW 4.9.1).
rem
rem   scripts\build-windows.bat [QtDir]
rem
rem QtDir defaults to C:\Qt\Qt5.4.2\5.4\mingw491_32 (the Qt 5.4.2 installer default).
rem Output: dist\roll-mgr\ (ready to copy or zip) and dist\roll-mgr-<version>-win32.zip

setlocal enabledelayedexpansion
set ROOT=%~dp0..
set QTDIR=%~1
if "%QTDIR%"=="" set QTDIR=C:\Qt\Qt5.4.2\5.4\mingw491_32
set MINGW=%QTDIR%\..\..\Tools\mingw491_32\bin
if not exist "%QTDIR%\bin\qmake.exe" (
    echo Qt not found in %QTDIR%. Pass the Qt directory as the first argument.
    exit /b 1
)
rem keep other toolchains (and sh.exe, which breaks mingw32-make) out of PATH
set PATH=%QTDIR%\bin;%MINGW%;%SystemRoot%\system32;%SystemRoot%;%SystemRoot%\System32\Wbem

set BUILD=%ROOT%\build-win
if not exist "%BUILD%" mkdir "%BUILD%"
pushd "%BUILD%"
qmake "%ROOT%\roll-mgr.pro" -r -spec win32-g++ "CONFIG-=debug_and_release" "CONFIG+=release" || goto :error
mingw32-make -j%NUMBER_OF_PROCESSORS% || goto :error

echo.
echo === Running unit tests
rem the unpacked (unpatched) Qt does not know its own plugin folder
set QT_PLUGIN_PATH=%QTDIR%\plugins
if exist test-results.txt del test-results.txt
tests\tst_core.exe -o test-results.txt,txt
set TESTRC=%ERRORLEVEL%
if exist test-results.txt type test-results.txt
findstr /b /c:"Totals:" test-results.txt >nul 2>&1 || set TESTRC=no-result
if not "%TESTRC%"=="0" (
    echo Unit tests failed, exit code %TESTRC%
    goto :error
)
popd

echo.
echo === Packaging
set DIST=%ROOT%\dist\roll-mgr
if exist "%DIST%" rmdir /s /q "%DIST%"
mkdir "%DIST%"
copy /y "%BUILD%\bin\roll-mgr.exe" "%DIST%\" >nul || goto :error
windeployqt --release --no-translations "%DIST%\roll-mgr.exe" || goto :error
rem only the SQLite driver is used
for %%d in (qsqlmysql qsqlodbc qsqlpsql) do if exist "%DIST%\sqldrivers\%%d.dll" del "%DIST%\sqldrivers\%%d.dll"
rem MinGW runtime
for %%f in (libgcc_s_dw2-1.dll libstdc++-6.dll libwinpthread-1.dll) do (
    if exist "%QTDIR%\bin\%%f" copy /y "%QTDIR%\bin\%%f" "%DIST%\" >nul
)
rem our translations + Qt's own Chinese strings
if not exist "%DIST%\translations" mkdir "%DIST%\translations"
copy /y "%BUILD%\bin\translations\*.qm" "%DIST%\translations\" >nul
for %%f in (qt_zh_CN.qm qtbase_zh_CN.qm) do (
    if exist "%QTDIR%\translations\%%f" copy /y "%QTDIR%\translations\%%f" "%DIST%\translations\" >nul
)
copy /y "%ROOT%\README.md" "%DIST%\" >nul
copy /y "%ROOT%\LICENSE" "%DIST%\LICENSE.txt" >nul
if not exist "%DIST%\samples" mkdir "%DIST%\samples"
copy /y "%ROOT%\samples\*.*" "%DIST%\samples\" >nul

echo.
echo Done: %DIST%
echo Create an empty "data" folder next to roll-mgr.exe to run in portable mode.
exit /b 0

:error
echo Build failed.
popd
exit /b 1
