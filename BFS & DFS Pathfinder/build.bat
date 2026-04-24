@echo off
REM ─────────────────────────────────────────────────────────────────────
REM  build.bat  -  One-click build for DAA Pathfinder (Windows / MinGW)
REM  Requirements: CMake in PATH, MinGW (g++) in PATH, SFML folder present
REM ─────────────────────────────────────────────────────────────────────

echo [DAA Pathfinder] Cleaning old build cache...
if exist build rmdir /s /q build
mkdir build
cd build

echo [DAA Pathfinder] Configuring with CMake...
cmake .. -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 (
    echo.
    echo [ERROR] CMake configuration failed. Check the output above.
    cd ..
    pause
    exit /b 1
)

echo.
echo [DAA Pathfinder] Compiling...
cmake --build . --config Release
if errorlevel 1 (
    echo.
    echo [ERROR] Build failed. Check the output above for errors.
    cd ..
    pause
    exit /b 1
)

cd ..
echo.
echo ╔══════════════════════════════════════════╗
echo ║  Build Complete!                         ║
echo ║  Run:  bin\DAA_Pathfinder.exe            ║
echo ║  Test: bin\test_algorithms.exe           ║
echo ╚══════════════════════════════════════════╝
echo.
pause
