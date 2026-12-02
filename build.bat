@echo off
setlocal
cd /d "%~dp0"
call :main %*
set "RC=%errorlevel%"
echo.
if "%RC%"=="0" (echo [DONE]) else (echo [FAILED] exit code %RC%)
if not defined NOPAUSE pause
exit /b %RC%

:main
rem Usage: build.bat [clean|install]   (set GD_DIR for install, NOPAUSE=1 to skip the final pause)
echo [INFO] Working directory: %CD%

if not exist CMakeLists.txt (
    echo [ERROR] CMakeLists.txt not found here. Extract the zip first and run build.bat from the mh-overlay folder.
    exit /b 1
)
if "%GEODE_SDK%"=="" (
    echo [ERROR] GEODE_SDK is not set. Run "geode sdk install" or set it to your Geode SDK folder.
    exit /b 1
)
echo [INFO] GEODE_SDK = %GEODE_SDK%
if not exist "%GEODE_SDK%\CMakeLists.txt" (
    echo [ERROR] No CMakeLists.txt inside GEODE_SDK.
    exit /b 1
)
for %%T in (geode cmake git) do (
    where %%T >nul 2>nul
    if errorlevel 1 (
        echo [ERROR] "%%T" was not found in PATH.
        exit /b 1
    )
)
echo [INFO] geode CLI:
geode --version
echo [INFO] SDK version:
geode sdk version

if /i "%~1"=="clean" (
    echo [INFO] Cleaning build folder...
    if exist build rmdir /s /q build
)

echo [INFO] Running: geode build
geode build
if errorlevel 1 (
    echo [ERROR] "geode build" failed. Read the output above this line.
    exit /b 1
)

set "MODFILE="
for /r %%F in (*.geode) do set "MODFILE=%%F"
if "%MODFILE%"=="" (
    echo [ERROR] geode build succeeded but no .geode file exists anywhere under %CD%.
    echo         Folders here:
    dir /b /ad
    exit /b 1
)
echo [OK] Built: %MODFILE%

if /i "%~1"=="install" (
    if "%GD_DIR%"=="" (
        echo [ERROR] Set GD_DIR to your Geometry Dash folder to use "install".
        exit /b 1
    )
    if not exist "%GD_DIR%\geode\mods" mkdir "%GD_DIR%\geode\mods"
    copy /y "%MODFILE%" "%GD_DIR%\geode\mods\" >nul || exit /b 1
    echo [OK] Installed to %GD_DIR%\geode\mods
)
exit /b 0
