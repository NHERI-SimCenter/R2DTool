@echo off
setlocal enabledelayedexpansion

:: makeWin.bat -- Build R2D for Windows using MSVC + Ninja + Conan
::
:: Prerequisites (edit the CONFIG section below to match your machine):
::   - Visual Studio 2022 Community with C++ workload
::   - Qt 6 installed at QT path, the same version as the Qt that comes with QGIS (CMake checks this)
::   - Conan 2 on PATH
::   - QGIS: run makeWinDEPS.bat once
::   - For --release: 7-Zip, OpenSees, Dakota, and a Python 3.12 embedded zip
::
:: Usage:
::   makeWin.bat              -- dev build, start it with build\runR2D.bat
::   makeWin.bat --release    -- full deployable bundle + zip, build\R2D_Windows_Download
::   makeWin.bat --wipe       -- delete build dir before building
::   makeWin.bat -r -w        -- wipe build folder then release build

:: =====================================================================
:: CONFIG -- adjust these paths for your machine
::   (each can be overridden by setting the env variable before calling, e.g. in CI)
:: =====================================================================
if not defined QT               set "QT=C:\Qt6\6.11.3\msvc2022_64"
if not defined SEVENZIP         set "SEVENZIP=C:\Program Files\7-Zip\7z.exe"
if not defined VCVARS           set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined pathToOpenSees   set "pathToOpenSees=%USERPROFILE%\bin\OpenSees3.8.0"
if not defined pathToDakota     set "pathToDakota=%USERPROFILE%\dakota\dakota6.24"
if not defined pathToPython     set "pathToPython=%USERPROFILE%\python_releases\python3.12.zip"
if not defined APPLICATIONS_DIR set "APPLICATIONS_DIR=%~dp0..\SimCenterBackendApplications\applications"
:: =====================================================================

set "QGIS_VERSION=4.4.1"
set "PROJECT_NAME=R2D"
set "CONAN_PROFILE=default"
set "BUILD_DIR=build"
set "RELEASE=NO"
set "RELEASE_FLAG=-DNO_RELEASE"
set "WIPE=FALSE"

cd /d "%~dp0"
for %%i in ("%~dp0..") do set "QGIS_ROOT=%%~fi\QGIS-%QGIS_VERSION%"
set "OSGEO=%QGIS_ROOT%\OSGeo4W"

:: ---- Argument parsing ----

:parse_args
if "%~1"=="" goto :args_done
if /i "%~1"=="--release" goto :arg_release
if /i "%~1"=="-r"        goto :arg_release
if /i "%~1"=="--wipe"    goto :arg_wipe
if /i "%~1"=="-w"        goto :arg_wipe

echo Unknown argument: %~1
echo Usage: %~nx0 [--release^|-r] [--wipe^|-w]
exit /b 1

:arg_release
set "RELEASE=YES"
set "RELEASE_FLAG=-D_SC_RELEASE"
shift
goto :parse_args

:arg_wipe
set "WIPE=TRUE"
shift
goto :parse_args

:args_done

echo.
echo Project      : %PROJECT_NAME%
echo Conan profile: %CONAN_PROFILE%
echo Build dir    : %BUILD_DIR%
echo Release      : %RELEASE%
echo QGIS         : %QGIS_ROOT%
echo Qt           : %QT%
echo.

:: ---- Pre-flight checks ----

if not exist "!VCVARS!" (
    echo FAIL: vcvars64.bat not found at !VCVARS!
    exit /b 1
)
if not exist "!QT!\bin\qmake.exe" (
    echo FAIL: Qt not found at !QT!
    exit /b 1
)
for %%d in ("!OSGEO!\apps\qgis\lib\qgis_app.lib" "!QGIS_ROOT!\include\source" "!QGIS_ROOT!\include\generated" "!QGIS_ROOT!\DEPS\include") do (
    if not exist "%%~d" (
        echo FAIL: %%~d not found. Run makeWinDEPS.bat first.
        exit /b 1
    )
)
where conan >nul 2>&1
if errorlevel 1 (
    echo FAIL: 'conan' not found on PATH. Please install Conan 2.
    exit /b 1
)
if not exist "unwanted_apps.txt" (
    echo FAIL: unwanted_apps.txt not found in project root
    exit /b 1
)

:: Release-only pre-flight checks
if "%RELEASE%"=="YES" (
    if not exist "!SEVENZIP!" (
        echo FAIL: 7-Zip not found at !SEVENZIP!
        exit /b 1
    )
    if not exist "!APPLICATIONS_DIR!" (
        echo FAIL: SimCenterBackendApplications not found at !APPLICATIONS_DIR!
        exit /b 1
    )
    if not exist "!pathToOpenSees!" (
        echo FAIL: OpenSees not found at !pathToOpenSees!
        exit /b 1
    )
    if not exist "!pathToDakota!" (
        echo FAIL: Dakota not found at !pathToDakota!
        exit /b 1
    )
    if not exist "!pathToPython!" (
        echo FAIL: Python zip not found at !pathToPython!
        exit /b 1
    )
)

:: ---- Initialize MSVC environment (required for Ninja) ----

call "!VCVARS!"

where ninja >nul 2>&1
if errorlevel 1 (
    echo FAIL: ninja not found on PATH. Install it, e.g. choco install ninja, or add the VS CMake tools component.
    exit /b 1
)

:: ---- Wipe build dir if requested ----

if "%WIPE%"=="TRUE" (
    if exist "%BUILD_DIR%" (
        echo Cleaning up old build directory...
        rmdir /s /q "%BUILD_DIR%"
    )
)

:: ---- Conan install (conanfile2.py is the one for CMake) ----

echo.
echo Running conan install...
echo.

conan install conanfile2.py --output-folder="%BUILD_DIR%" --build missing -s build_type=Release -pr "%CONAN_PROFILE%" -c tools.cmake.cmaketoolchain:generator=Ninja -c tools.cmake.cmaketoolchain:user_presets=""
if errorlevel 1 (
    echo.
    echo FAIL: Conan install failed.
    echo.
    exit /b 1
)

:: ---- CMake configure ----

echo.
echo Configuring CMake...
echo.

:: CMake wants forward slashes
set "QGIS_FWD=!QGIS_ROOT:\=/!"
set "QT_FWD=!QT:\=/!"

:: --fresh: do not reuse Qt and QGIS paths remembered from an earlier configure
:: FORCE_RESPONSE_FILE: QGIS has so many include folders that the compile command gets too long
cmake --fresh -B "%BUILD_DIR%" -S . ^
    -G Ninja ^
    -DCMAKE_TOOLCHAIN_FILE="%BUILD_DIR%\conan_toolchain.cmake" ^
    -DCMAKE_BUILD_TYPE=Release ^
    -DCMAKE_CXX_FLAGS="/DWIN32 /EHsc %RELEASE_FLAG%" ^
    -DCMAKE_NINJA_FORCE_RESPONSE_FILE=ON ^
    -DCMAKE_PREFIX_PATH="!QT_FWD!" ^
    -DQGIS_ROOT="!QGIS_FWD!" ^
    -DQGIS_DEPS_INCLUDE_DIR="!QGIS_FWD!/DEPS/include" ^
    -DQt6Keychain_DIR="!QGIS_FWD!/OSGeo4W/apps/Qt6/lib/cmake/Qt6Keychain" ^
    -DQCA_INCLUDE_DIR="!QGIS_FWD!/DEPS/include/QtCrypto" ^
    -DQSCINTILLA_INCLUDE_DIR="!QGIS_FWD!/DEPS/include"
if errorlevel 1 (
    echo.
    echo FAIL: CMake configure failed.
    echo.
    exit /b 1
)

:: ---- Build ----

:: Touch main entry points so the version string baked into them is always fresh
copy /b WorkflowAppR2D.cpp +,, >nul 2>&1
copy /b main.cpp +,, >nul 2>&1
if exist "%BUILD_DIR%\%PROJECT_NAME%.exe" del /f /q "%BUILD_DIR%\%PROJECT_NAME%.exe"

echo.
echo Building...
echo.

cmake --build "%BUILD_DIR%"
if errorlevel 1 (
    echo.
    echo FAIL: CMake build failed.
    echo.
    exit /b 1
)

:: ---- Folder the app runs from: the build dir, or for a release a new folder for the zip ----

if "%RELEASE%"=="YES" (
    set "APP_DIR=%BUILD_DIR%\%PROJECT_NAME%_Windows_Download"
    if exist "!APP_DIR!" rmdir /s /q "!APP_DIR!"
    mkdir "!APP_DIR!"
    call :deployQGIS
    if errorlevel 1 exit /b 1
) else (
    set "APP_DIR=%BUILD_DIR%"
)

:: ---- Copy Examples, Databases and Applications to the app folder ----
::
:: robocopy /MIR copies only what changed, and deletes what is no longer in the source, so a dev
:: build does not copy GBs each time. opensees and dakota are excluded from the mirror of the
:: applications, as they are copied into it after.

echo.
echo Copying Examples, Databases and applications to %APP_DIR% ...
echo.

if not exist "%APP_DIR%\Examples" mkdir "%APP_DIR%\Examples"
call :copyToApp "..\R2DExamples\Examples.json" "%APP_DIR%\Examples"                                                                   || exit /b 1
call :copyToApp "%APPLICATIONS_DIR%\performRegionalEventSimulation\regionalWindField\database\historical_storm" "%APP_DIR%\Databases" || exit /b 1
call :copyToApp "%APPLICATIONS_DIR%" "%APP_DIR%\applications" "%APP_DIR%\applications\opensees" "%APP_DIR%\applications\dakota" "%APP_DIR%\applications\python" || exit /b 1
call :copyToApp "%pathToOpenSees%" "%APP_DIR%\applications\opensees"                                                                 || exit /b 1
call :copyToApp "%pathToDakota%" "%APP_DIR%\applications\dakota"                                                                     || exit /b 1

echo Removing unwanted applications:
for /f "usebackq tokens=* eol=#" %%a in ("unwanted_apps.txt") do (
    set "app=%%a"
    set "app=!app:/=\!"
    rem drop spaces before and after the name
    for %%b in (!app!) do set "app=%%b"
    if exist "%APP_DIR%\applications\!app!" (
        echo   Removing: !app!
        rmdir /s /q "%APP_DIR%\applications\!app!"
    )
)

if "%RELEASE%"=="NO" (
    call :writeRunScript
    echo.
    echo Build complete, start it with: %BUILD_DIR%\run%PROJECT_NAME%.bat
    echo.
    exit /b 0
)

:: ===============================
:: Release Build
:: ===============================

echo.
echo Building release bundle...
echo.

:: ---- Extract embedded Python and install SimCenter packages ----

echo.
echo Extracting Python and installing nheri-simcenter...
echo.

"%SEVENZIP%" x "%pathToPython%" -o"%APP_DIR%\applications\" -y
if errorlevel 1 (
    echo FAIL: Python extraction failed.
    exit /b 1
)

set "PYTHON=%APP_DIR%\applications\python\python.exe"
if not exist "%PYTHON%" (
    echo FAIL: python.exe not found at !PYTHON! after extraction.
    exit /b 1
)

"%PYTHON%" -m pip install pip --upgrade
"%PYTHON%" -m pip install nheri-simcenter[r2d] --upgrade
if errorlevel 1 (
    echo FAIL: pip install of nheri-simcenter failed.
    exit /b 1
)

:: ---- Clean up __pycache__ directories ----

for /d /r "%APP_DIR%" %%d in (__pycache__) do (
    if exist "%%d" rmdir /s /q "%%d"
)

echo Cleanup complete.

:: ---- Zip the release bundle ----

echo.
echo Creating release zip...
echo.

pushd "%BUILD_DIR%"
set "RELEASE_ZIP=%PROJECT_NAME%_Windows_Download.zip"
if exist "%RELEASE_ZIP%" del "%RELEASE_ZIP%"
"%SEVENZIP%" a -tzip "%RELEASE_ZIP%" "%PROJECT_NAME%_Windows_Download"
if errorlevel 1 (
    popd
    echo FAIL: 7-Zip packaging failed.
    exit /b 1
)
popd

echo.
echo Release build complete: %BUILD_DIR%\%PROJECT_NAME%_Windows_Download.zip
echo.
exit /b 0


:: =====================================================================
:: Subroutines
:: =====================================================================

:: ---- copyToApp <file or folder> <destination folder> [folders in destination to keep] ----
:: A release needs them all, otherwise skip what is not there, e.g. in a CI build-only job

:copyToApp
if exist "%~1\*" (
    set "KEEP="
    if not "%~3"=="" set "KEEP=/XD "%~3" "%~4" "%~5""
    robocopy "%~1" "%~2" /MIR /NFL /NDL /NJH /NJS /NP /R:1 /W:1 !KEEP! >nul
    if errorlevel 8 (
        echo FAIL: could not copy %~1 to %~2
        exit /b 1
    )
    exit /b 0
)
if exist "%~1" (
    copy /y "%~1" "%~2\" >nul
    exit /b 0
)
if "%RELEASE%"=="YES" (
    echo FAIL: %~1 not found.
    exit /b 1
)
echo WARNING: %~1 not found, app built without it
exit /b 0


:: ---- Script to start a dev build: it needs the QGIS libraries and their Qt, as in OSGeo4W's own qgis.bat. ----
:: ---- The Qt in QT is not used when running, as two copies of Qt in one program would crash               ----

:writeRunScript
(
    echo @echo off
    echo setlocal
    echo call "!OSGEO!\bin\o4w_env.bat"
    echo call "!OSGEO!\bin\qt6_env.bat"
    echo path !OSGEO!\apps\qgis\bin;%%PATH%%
    echo set "QGIS_PREFIX_PATH=!QGIS_FWD!/OSGeo4W/apps/qgis"
    echo set "QT_PLUGIN_PATH=!OSGEO!\apps\qgis\qtplugins;!OSGEO!\apps\Qt6\plugins"
    echo set "GDAL_FILENAME_IS_UTF8=YES"
    echo :: R2D runs its workflows with your own Python, not the one of QGIS
    echo set "PYTHONHOME="
    echo set "PYTHONPATH="
    echo :: o4w_env.bat sets it to the Python of QGIS, the workflow would then run its apps with that one
    echo set "PYTHONEXECUTABLE="
    echo "%%~dp0%PROJECT_NAME%.exe" %%*
    echo :: the exit code of R2D, e.g. for CI running examples with -t and -o
    echo exit /b %%ERRORLEVEL%%
) > "%BUILD_DIR%\run%PROJECT_NAME%.bat"
exit /b 0


:: ---- deployQGIS: R2D.exe with the Qt and QGIS from OSGeo4W, all in APP_DIR ----
::
:: windeployqt of OSGeo4W copies its Qt, never the one in QT, as two copies of Qt would crash.
:: QGIS looks for its plugins and resources next to R2D.exe, PROJ and GDAL for their data in
:: share (main.cpp tells them). The other libraries come from OSGeo4W: all those needed by
:: R2D, the plugins and the libraries copied, repeated as libraries copied can need others.

:deployQGIS
set "QGIS_APP=%OSGEO%\apps\qgis"

echo.
echo Deploying %PROJECT_NAME% with the Qt and QGIS of OSGeo4W...
echo.

:: the QML files of QGIS, so windeployqt adds the QML modules they use (e.g. its welcome screen)
set "QGIS_QML=%QGIS_ROOT%\include\source\src\app\qml"
if not exist "%QGIS_QML%" (
    echo FAIL: %QGIS_QML% not found. Run makeWinDEPS.bat again.
    exit /b 1
)

copy "%BUILD_DIR%\%PROJECT_NAME%.exe" "%APP_DIR%\" >nul || exit /b 1

:: PATH so windeployqt can look into the QGIS libraries R2D links to
:: --force-openssl: the OpenSSL TLS plugin, as when R2D runs with runR2D.bat (the libraries come below)
set "SAVED_PATH=%PATH%"
set "PATH=%QGIS_APP%\bin;%OSGEO%\apps\Qt6\bin;%OSGEO%\bin;%PATH%"
"%OSGEO%\apps\Qt6\bin\windeployqt.exe" --release --no-compiler-runtime --force-openssl --qmldir "%QGIS_QML%" "%APP_DIR%\%PROJECT_NAME%.exe"
set "WDQ_STATUS=%ERRORLEVEL%"
set "PATH=%SAVED_PATH%"
if not "%WDQ_STATUS%"=="0" (
    echo.
    echo FAIL: windeployqt failed.
    echo.
    exit /b 1
)

:: QGIS providers and data, without Python, translations and the developer tools
for %%d in (plugins resources svg images icons) do (
    robocopy "%QGIS_APP%\%%d" "%APP_DIR%\%%d" /E /NFL /NDL /NJH /NJS /NP >nul
    if errorlevel 8 (
        echo FAIL: could not copy %QGIS_APP%\%%d
        exit /b 1
    )
)
robocopy "%QGIS_APP%\qtplugins\sqldrivers" "%APP_DIR%\sqldrivers" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 exit /b 1
robocopy "%OSGEO%\share\proj" "%APP_DIR%\share\proj" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 exit /b 1
robocopy "%OSGEO%\apps\gdal\share\gdal" "%APP_DIR%\share\gdal" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 exit /b 1

:: loaded by name, nothing links to it
copy "%OSGEO%\bin\mod_spatialite.dll" "%APP_DIR%\" >nul || exit /b 1

echo.
echo Copying libraries needed from OSGeo4W...
echo.

set "SCAN=%BUILD_DIR%\deps_scan.txt"
set "NEXT=%BUILD_DIR%\deps_next.txt"
dir /s /b "%APP_DIR%\*.dll" "%APP_DIR%\*.exe" > "%SCAN%"

:deps_pass
type nul > "%NEXT%"
for /f "usebackq delims=" %%f in ("%SCAN%") do (
    for /f "tokens=1" %%n in ('dumpbin /nologo /dependents "%%f" ^| findstr /r /i /c:"^    [^ ]*\.dll"') do (
        if not exist "%APP_DIR%\%%n" call :copyLib %%n
    )
)
for %%s in ("%NEXT%") do if %%~zs gtr 0 (
    move /y "%NEXT%" "%SCAN%" >nul
    goto :deps_pass
)
del /q "%SCAN%" "%NEXT%"
exit /b 0

:: copy a library from OSGeo4W, if it is there (if not, it is one of Windows)
:copyLib
for %%d in ("%QGIS_APP%\bin" "%OSGEO%\apps\Qt6\bin" "%OSGEO%\bin") do (
    if exist "%%~d\%~1" (
        copy "%%~d\%~1" "%APP_DIR%\" >nul
        echo   %~1
        echo %APP_DIR%\%~1>> "%NEXT%"
        exit /b 0
    )
)
exit /b 0
