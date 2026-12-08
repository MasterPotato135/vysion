@echo off
setlocal EnableExtensions

rem ==========================================
rem Configuration
rem ==========================================

set "ROOT=%~dp0"
set "ROOT_INC=%ROOT:~0,-1%"
set "BIN=%ROOT%bin"
set "GXX=g++"

rem ==========================================
rem Build arguments
rem ==========================================

set "BUILD_VYSIONC=0"
set "BUILD_VYSION=0"

for %%A in (%*) do (
    if /I "%%~A"=="-vysionc" set "BUILD_VYSIONC=1"
    if /I "%%~A"=="vysionc" set "BUILD_VYSIONC=1"
    if /I "%%~A"=="-vysion" set "BUILD_VYSION=1"
    if /I "%%~A"=="vysion" set "BUILD_VYSION=1"
    if /I "%%~A"=="-all" (
        set "BUILD_VYSIONC=1"
        set "BUILD_VYSION=1"
    )
    if /I "%%~A"=="all" (
        set "BUILD_VYSIONC=1"
        set "BUILD_VYSION=1"
    )
)

if "%BUILD_VYSIONC%"=="0" if "%BUILD_VYSION%"=="0" (
    echo Usage: build.bat -vysionc ^| -vysion ^| -all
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
rem Projects
rem ==========================================

if "%BUILD_VYSIONC%"=="1" call :build_project vysionc vysionc.exe
if errorlevel 1 exit /b 1

if "%BUILD_VYSION%"=="1" call :build_project vysion vysion.exe
if errorlevel 1 exit /b 1

call :copy_runtime_dlls

echo.
echo [SUCCESS] Build completed.
exit /b 0


rem ==========================================
rem build_project <folder> <exe>
rem Compiles every .cpp under <folder> (except tests\) in one g++ command.
rem ==========================================

:build_project

set "NAME=%~1"
set "SRC=%ROOT%%~1"
set "OUT=%BIN%\%~2"
set "RSP=%TEMP%\%~1_%RANDOM%.rsp"

echo.
echo [BUILD] %NAME%
echo.

if not exist "%SRC%\" (
    echo [ERROR] Source directory not found: %SRC%
    exit /b 1
)

if exist "%RSP%" del "%RSP%"

for /R "%SRC%" %%F in (*.cpp) do (
    echo %%F | findstr /I /L /C:"\tests" >nul
    if errorlevel 1 echo "%%F">>"%RSP%"
)

if /I "%NAME%"=="vysion" (
    for /R "%ROOT%vysionc" %%F in (*.cpp) do (
        echo %%F | findstr /I /L /C:"\tests" >nul
        if errorlevel 1 (
            echo %%F | findstr /I /L /C:"\cli" >nul
            if errorlevel 1 echo "%%F">>"%RSP%"
        )
    )
)

if not exist "%RSP%" (
    echo [ERROR] No CPP files found in %SRC%
    exit /b 1
)

%GXX% -std=c++26 -O2 -Wall -Wextra -I"%ROOT_INC%" -I"%ROOT_INC%\vysionc" -I"%ROOT_INC%\vysion" @"%RSP%" -o "%OUT%"

set "RESULT=%ERRORLEVEL%"

del "%RSP%"

if not "%RESULT%"=="0" (
    echo [ERROR] %NAME% compilation failed.
    exit /b 1
)

echo [OK] %NAME% -^> %OUT%
exit /b 0


rem ==========================================
rem Runtime DLLs (copied once, after all builds)
rem ==========================================

:copy_runtime_dlls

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
exit /b 0