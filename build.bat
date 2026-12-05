
@echo off
setlocal EnableExtensions

rem ==========================================
rem Configuration
rem ==========================================

set "ROOT=%~dp0"
set "BIN=%ROOT%bin"
set "GXX=g++"

rem ==========================================
rem Build arguments
rem ==========================================

set "BUILD_VYSIONC=0"

for %%A in (%*) do (
    if /I "%%~A"=="-vysionc" set "BUILD_VYSIONC=1"
)

if "%BUILD_VYSIONC%"=="0" (
    echo Usage: build.bat -vysionc
    exit /b 1
)

rem ==========================================
rem Prepare output directory
rem ==========================================

if not exist "%BIN%\" (
    mkdir "%BIN%"
    if errorlevel 1 (
        echo [ERROR] Failed to create bin directory.
        exit /b 1
    )
)

rem ==========================================
rem VysionC
rem ==========================================

if "%BUILD_VYSIONC%"=="1" call :build_vysionc
if errorlevel 1 exit /b 1

echo.
echo [SUCCESS] Build completed.
exit /b 0


:build_vysionc

echo.
echo [BUILD] VysionC
echo.

set "SRC=%ROOT%vysionc"
set "OUT=%BIN%\vysionc.exe"
set "RSP=%TEMP%\vysionc_%RANDOM%.rsp"

if not exist "%SRC%\" (
    echo [ERROR] Source directory not found: %SRC%
    exit /b 1
)

if exist "%RSP%" del "%RSP%"

for /R "%SRC%" %%F in (*.cpp) do (
    echo "%%F">>"%RSP%"
)

if not exist "%RSP%" (
    echo [ERROR] Failed to create source list.
    exit /b 1
)

for %%F in ("%RSP%") do (
    if %%~zF EQU 0 (
        echo [ERROR] No CPP files found.
        del "%RSP%"
        exit /b 1
    )
)

%GXX% ^
    -std=c++26 ^
    -O2 ^
    -Wall ^
    -Wextra ^
    -I"%SRC%" ^
    @"%RSP%" ^
    -o "%OUT%"

set "RESULT=%ERRORLEVEL%"

del "%RSP%"

if not "%RESULT%"=="0" (
    echo [ERROR] VysionC compilation failed.
    exit /b 1
)

rem ==========================================
rem Runtime DLLs
rem ==========================================

echo.
echo [DLL] Copying GCC runtime dependencies...

for %%D in (
    libstdc++-6.dll
    libgcc_s_seh-1.dll
    libwinpthread-1.dll
) do (
    set "FOUND_DLL="
    for /f "delims=" %%P in ('where %%D 2^>nul') do (
        if not defined FOUND_DLL (
            copy /Y "%%P" "%BIN%\" >nul
            set "FOUND_DLL=1"
        )
    )
)

echo [OK] VysionC compiled.
echo Output: %OUT%

exit /b 0
