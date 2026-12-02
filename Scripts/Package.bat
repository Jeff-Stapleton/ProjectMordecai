@echo off
setlocal EnableExtensions EnableDelayedExpansion

set ENGINE_DIR=C:\Users\jeffd\Documents\Gamedev\UnrealEngine
set PROJECT_DIR=C:\Users\jeffd\Documents\Gamedev\ProjectMordecai
set PROJECT_FILE=%PROJECT_DIR%\ProjectMordecai.uproject
set RUNUAT=%ENGINE_DIR%\Engine\Build\BatchFiles\RunUAT.bat
set CONFIG=%1
if "%CONFIG%"=="" set CONFIG=Development
set ARCHIVE_DIR=%PROJECT_DIR%\PackagedBuilds

echo ============================================
echo  Packaging ProjectMordecai (Win64, %CONFIG%)
echo ============================================
echo  Output: %ARCHIVE_DIR%
echo ============================================
echo.

cmd /d /c call "%RUNUAT%" BuildCookRun ^
    -project="%PROJECT_FILE%" ^
    -noP4 ^
    -platform=Win64 ^
    -clientconfig=%CONFIG% ^
    -build ^
    -cook ^
    -CookAll ^
    -CookMapsOnly ^
    -stage ^
    -pak ^
    -archive ^
    -archivedirectory="%ARCHIVE_DIR%" ^
    -unattended ^
    -utf8output

set "UAT_EXIT=!ERRORLEVEL!"
if not "!UAT_EXIT!"=="0" (
    echo.
    echo ============================================
    echo  PACKAGING FAILED ^(exit code !UAT_EXIT!^)
    echo ============================================
    exit /b !UAT_EXIT!
)

call :SkipLegacyZip
set "ZIP_EXIT=!ERRORLEVEL!"
if not "!ZIP_EXIT!"=="0" (
    echo.
    echo ============================================
    echo  POST-PACKAGE STEP FAILED ^(exit code !ZIP_EXIT!^)
    echo ============================================
    exit /b !ZIP_EXIT!
)

echo.
echo ============================================
echo  PACKAGING SUCCEEDED
echo  Staged: %ARCHIVE_DIR%\Windows\
echo ============================================
exit /b 0

:SkipLegacyZip
echo.
echo ============================================
echo  ZIP SKIPPED: PowerShell Compress-Archive cannot package this build reliably.
echo  Use the staged build as the package output.
echo ============================================
exit /b 0
