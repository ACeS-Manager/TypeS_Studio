@echo off

:: ============================================================================
:: NOTES:
:: 1. Compiler: Portable green MinGW-w64 in .\mingw64\bin\g++.exe
:: 2. Target: AviUtl2 C++17 plugin (TypeS_Studio.aux2), static linked, UTF-8, -s
:: 3. Source Folders: .\include and .\src
:: ============================================================================

cd /d "%~dp0"
set "PATH=%CD%\mingw64\bin;%PATH%"

echo ========================================
echo   Building TypeS_Studio v1.0.0 (aux2)
echo ========================================
echo.

if not exist "mingw64\bin\g++.exe" goto no_gpp
if not exist "src" goto no_src
if not exist "include" goto no_inc

echo Compiling src/*.cpp with MinGW-w64...

"mingw64\bin\g++.exe" -O2 -shared -std=c++17 ^
    -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
    -I include -I . ^
    -s -static -static-libgcc -static-libstdc++ ^
    -Wl,--kill-at ^
    src/types_common.cpp ^
    src/types_log_window.cpp ^
    src/types_parser.cpp ^
    src/types_audio_cache.cpp ^
    src/types_video_engine.cpp ^
    src/types_audio_engine.cpp ^
    src/dllmain.cpp ^
    -o TypeS_Studio.aux2 ^
    -lgdi32 -luser32 -lshell32

if %ERRORLEVEL% neq 0 goto fail
echo.
echo ========================================
echo  [SUCCESS] TypeS_Studio.aux2 generated!
echo ========================================
pause
exit /b 0

:no_gpp
echo [ERROR] Cannot find mingw64\bin\g++.exe
pause
exit /b 1

:no_src
echo [ERROR] Cannot find src folder
pause
exit /b 1

:no_inc
echo [ERROR] Cannot find include folder
pause
exit /b 1

:fail
echo.
echo ========================================
echo  [FAILED] Build failed! Check errors above.
echo ========================================
pause
exit /b 1
