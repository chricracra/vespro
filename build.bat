@echo off
rem Compila Vespro.exe con il compilatore portatile in tools\ (o con clang++/g++ nel PATH).
rem "build.bat nopause" compila e basta, senza aspettare tasti (per gli script).
setlocal
cd /d "%~dp0"

set "CXX="
for /d %%D in ("tools\llvm-mingw-*") do set "CXX=%%~fD\bin\x86_64-w64-mingw32-clang++.exe"
if not defined CXX where x86_64-w64-mingw32-clang++ >nul 2>nul && set "CXX=x86_64-w64-mingw32-clang++"
if not defined CXX where g++ >nul 2>nul && set "CXX=g++"
if not defined CXX (
    echo Nessun compilatore trovato. Scarica llvm-mingw ^(ucrt, x86_64^) da
    echo https://github.com/mstorsjo/llvm-mingw/releases ed estrailo nella cartella tools\
    goto errore
)

if not exist build mkdir build
echo Compilazione in corso, ci vuole qualche secondo...
"%CXX%" -std=c++17 -O2 -static -municode -mwindows -Wall -Wno-unused-function -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 ^
    src\unity.cpp -o build\Vespro.exe ^
    -ld3d11 -ldxgi -ld3dcompiler_47 -lwindowscodecs -lole32 -luuid -lwinmm -luser32 -lgdi32 -lshell32 -ldxguid
if errorlevel 1 (
    echo.
    echo Compilazione fallita. Se il gioco e' aperto, chiudilo e riprova.
    goto errore
)

echo.
echo Compilazione riuscita: build\Vespro.exe
if /i "%~1"=="nopause" exit /b 0
echo.
echo Premi un tasto per avviare il gioco, oppure chiudi questa finestra.
pause >nul
start "" "%~dp0build\Vespro.exe"
exit /b 0

:errore
echo.
if /i not "%~1"=="nopause" pause
exit /b 1
