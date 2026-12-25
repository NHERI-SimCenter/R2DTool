@echo off
setlocal enabledelayedexpansion

:: makeWin.bat -- Build R2D for Windows using MSVC + Ninja + Conan
::
:: Prerequisites (edit the CONFIG section below to match your machine):
::   - Visual Studio 2022 Community with C++ workload
::   - Qt 6 installed at QT path, the same version as the Qt that comes with QGIS (CMake checks this)
::   - Conan 2 on PATH
::   - QGIS: run makeWinDEPS.bat once
::
:: Usage:
::   makeWin.bat              -- dev build, start it with build\runR2D.bat
::   makeWin.bat --wipe       -- delete build dir before building

:: =====================================================================
:: CONFIG -- adjust these paths for your machine
::   (can be overridden by setting the env variable before calling, e.g. in CI)
:: =====================================================================
if not defined QT     set "QT=C:\Qt6\6.11.3\msvc2022_64"
if not defined VCVARS set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
:: =====================================================================

set "QGIS_VERSION=4.4.1"
set "PROJECT_NAME=R2D"
set "CONAN_PROFILE=default"
set "BUILD_DIR=build"
set "RELEASE_FLAG=-DNO_RELEASE"
set "WIPE=FALSE"

cd /d "%~dp0"
for %%i in ("%~dp0..") do set "QGIS_ROOT=%%~fi\QGIS-%QGIS_VERSION%"
set "OSGEO=%QGIS_ROOT%\OSGeo4W"

:: ---- Argument parsing ----

:parse_args
if "%~1"=="" goto :args_done
if /i "%~1"=="--wipe" goto :arg_wipe
if /i "%~1"=="-w"     goto :arg_wipe

echo Unknown argument: %~1
echo Usage: %~nx0 [--wipe^|-w]
exit /b 1

:arg_wipe
set "WIPE=TRUE"
shift
goto :parse_args

:args_done

echo.
echo Project      : %PROJECT_NAME%
echo Conan profile: %CONAN_PROFILE%
echo Build dir    : %BUILD_DIR%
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

:: Touch main.cpp so the version string baked into it is always fresh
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

:: ---- Examples ----

if exist "..\R2DExamples\Examples.json" (
    if not exist "%BUILD_DIR%\Examples" mkdir "%BUILD_DIR%\Examples"
    copy /y "..\R2DExamples\Examples.json" "%BUILD_DIR%\Examples\" >nul
) else (
    echo WARNING: ..\R2DExamples\Examples.json not found, R2D built without it
)

:: ---- Script to start R2D: it needs the QGIS libraries and their Qt, as in OSGeo4W's own qgis.bat. ----
:: ---- The Qt in QT is not used when running, as two copies of Qt in one program would crash        ----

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
    echo "%%~dp0%PROJECT_NAME%.exe" %%*
) > "%BUILD_DIR%\run%PROJECT_NAME%.bat"

echo.
echo Build complete, start it with: %BUILD_DIR%\run%PROJECT_NAME%.bat
echo.
exit /b 0
