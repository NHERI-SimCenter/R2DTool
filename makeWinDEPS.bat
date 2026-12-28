@echo off
setlocal

:: Usage: makeWinDEPS.bat
::
:: Sets up the prebuilt QGIS that makeWin.bat builds R2D with, no QGIS build needed:
::   ..\QGIS-<version>\OSGeo4W             QGIS, Qt and all libraries, from the OSGeo4W
::                                         installer that qgis.org uses for Windows
::   ..\QGIS-<version>\include\source      headers from the matching QGIS source
::   ..\QGIS-<version>\include\generated   headers a QGIS build would generate
::   ..\QGIS-<version>\DEPS\include        GDAL, SQLite, QCA and QScintilla headers
::   ..\QGIS-<version>\packages            the downloaded OSGeo4W packages, kept so the same
::                                         QGIS can be installed again from them
::
:: Qt itself has to be installed separately, as for the other SimCenter tools.
:: It has to be the version that comes with QGIS: 6.11.3 for QGIS 4.4.1
::
:: Steps already done are skipped, delete a folder to have it redone.
:: OSGeo4W only offers its current QGIS. When it moves on, this script says so and
:: QGIS_VERSION has to be changed here and in makeWin.bat

set "QGIS_VERSION=4.4.1"
set "QGIS_TAG=final-%QGIS_VERSION:.=_%"

for %%i in ("%~dp0..") do set "QGIS_ROOT=%%~fi\QGIS-%QGIS_VERSION%"
set "OSGEO=%QGIS_ROOT%\OSGeo4W"
set "INCLUDE=%QGIS_ROOT%\include"
set "WORK=%QGIS_ROOT%\work"
:: the downloaded packages and installer are kept here, as OSGeo4W only offers its current QGIS
set "DOWNLOADS=%QGIS_ROOT%\packages"
set "SITE=https://download.osgeo.org/osgeo4w/v2"
set "PACKAGES=qgis,qgis-devel,qca-qt6-devel,qscintilla-qt6-devel,qwt-qt6-devel,qtkeychain-qt6-devel,gdal-devel,sqlite3-devel"

:: the Windows ones, not those of Git
set "CURL=%SystemRoot%\System32\curl.exe"
set "TAR=%SystemRoot%\System32\tar.exe"

if not exist "%QGIS_ROOT%" mkdir "%QGIS_ROOT%"
if not exist "%INCLUDE%" mkdir "%INCLUDE%"
if exist "%WORK%" rmdir /s /q "%WORK%"
mkdir "%WORK%"

:: ---- QGIS, Qt and libraries ----

if exist "%OSGEO%\apps\qgis\lib\qgis_app.lib" if exist "%OSGEO%\apps\qgis\bin\qgis_app.dll" goto :have_osgeo

echo.
echo --- QGIS, Qt and libraries from OSGeo4W, about 600 MB to download
echo.
if not exist "%DOWNLOADS%" mkdir "%DOWNLOADS%"
"%CURL%" -fL --retry 3 -o "%DOWNLOADS%\osgeo4w-setup.exe" "%SITE%/osgeo4w-setup.exe"
if errorlevel 1 (
    echo FAIL: could not download the OSGeo4W installer.
    exit /b 1
)

start /wait "" "%DOWNLOADS%\osgeo4w-setup.exe" --advanced --autoaccept --quiet-mode --arch x86_64 ^
    --only-site --site "%SITE%" --root "%OSGEO%" --local-package-dir "%DOWNLOADS%" ^
    --no-desktop --no-shortcuts --no-startmenu --packages %PACKAGES%

:: the installer does not report failures, so look at what it installed
if not exist "%OSGEO%\apps\qgis\lib\qgis_app.lib" goto :osgeo_failed
if not exist "%OSGEO%\apps\qgis\bin\qgis_app.dll" goto :osgeo_failed
goto :have_osgeo

:osgeo_failed
echo FAIL: the OSGeo4W installer did not install QGIS, see %OSGEO%\var\log\setup.log.full
exit /b 1

:have_osgeo

findstr /r /c:"_QGIS_VERSION .%QGIS_VERSION%-" "%OSGEO%\apps\qgis\include\qgsconfig.h" >nul
if errorlevel 1 (
    echo FAIL: OSGeo4W installed another QGIS than %QGIS_VERSION%:
    findstr /c:"#define _QGIS_VERSION " "%OSGEO%\apps\qgis\include\qgsconfig.h"
    exit /b 1
)

:: ---- QGIS headers: those of the QGIS application itself are not in OSGeo4W ----
:: ---- and its QML files, for windeployqt to find the QML modules QGIS uses   ----

if exist "%INCLUDE%\source\src\app\qml" goto :have_source

echo.
echo --- QGIS %QGIS_VERSION% source headers and QML files
echo.
"%CURL%" -fL --retry 3 -o "%WORK%\qgis.tgz" "https://github.com/qgis/QGIS/archive/refs/tags/%QGIS_TAG%.tar.gz"
if errorlevel 1 (
    echo FAIL: could not download the QGIS source.
    exit /b 1
)

:: a QGIS set up by an earlier version of this script has the headers, only the QML is missing
if exist "%INCLUDE%\source" (
    "%TAR%" -xzf "%WORK%\qgis.tgz" -C "%INCLUDE%\source" --strip-components=1 --include=*/src/app/qml/*
    if errorlevel 1 (
        echo FAIL: could not extract the QGIS QML files.
        exit /b 1
    )
    goto :have_source
)

mkdir "%WORK%\source"
"%TAR%" -xzf "%WORK%\qgis.tgz" -C "%WORK%\source" --strip-components=1 --include=*/src/*.h --include=*/external/*.h --include=*/external/*.hpp --include=*/src/app/qml/*
if errorlevel 1 (
    echo FAIL: could not extract the QGIS headers.
    exit /b 1
)
move "%WORK%\source" "%INCLUDE%\source" >nul
if errorlevel 1 exit /b 1

:have_source

:: ---- Headers generated when QGIS was built ----

if exist "%INCLUDE%\generated" goto :have_generated

echo.
echo --- QGIS %QGIS_VERSION% generated headers
echo.
mkdir "%WORK%\generated\ui"
copy "%OSGEO%\apps\qgis\include\ui_*.h" "%WORK%\generated\ui\" >nul
if errorlevel 1 exit /b 1
for %%f in (qgsconfig qgis_core qgis_gui qgis_native qgis_analysis qgis_3d) do (
    copy "%OSGEO%\apps\qgis\include\%%f.h" "%WORK%\generated\" >nul || exit /b 1
)

:: qgis_app.h is not in OSGeo4W
(
    echo #ifndef APP_EXPORT_H
    echo #define APP_EXPORT_H
    echo #define APP_EXPORT __declspec^(dllimport^)
    echo #define APP_NO_EXPORT
    echo #endif
) > "%WORK%\generated\qgis_app.h"

move "%WORK%\generated" "%INCLUDE%\generated" >nul
if errorlevel 1 exit /b 1

:have_generated

:: ---- Headers of libraries, apart from the others in OSGeo4W as R2D gets ----
:: ---- Qt from its own install, and zlib, curl and json from Conan        ----

if exist "%QGIS_ROOT%\DEPS" goto :have_deps

mkdir "%WORK%\DEPS\include"
for %%f in (cpl gdal ogr sqlite3) do (
    copy "%OSGEO%\include\%%f*.h*" "%WORK%\DEPS\include\" >nul || exit /b 1
)
for %%d in (QtCrypto Qsci) do (
    xcopy /s /e /i /q "%OSGEO%\apps\Qt6\include\%%d" "%WORK%\DEPS\include\%%d" >nul || exit /b 1
)
move "%WORK%\DEPS" "%QGIS_ROOT%\DEPS" >nul
if errorlevel 1 exit /b 1

:have_deps

rmdir /s /q "%WORK%"

echo.
echo QGIS %QGIS_VERSION% is ready in %QGIS_ROOT%
echo.
exit /b 0
