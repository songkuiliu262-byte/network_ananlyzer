@echo off
chcp 65001 >nul
title Rhodes Island — Network Security Center

cls
echo.
echo  ╔══════════════════════════════════════════════════════════════╗
echo  ║  ██████╗ ██╗  ██╗ ██████╗ ██████╗ ███████╗███████╗         ║
echo  ║  ██╔══██╗██║  ██║██╔═══██╗██╔══██╗██╔════╝██╔════╝         ║
echo  ║  ██████╔╝███████║██║   ██║██║  ██║█████╗  ███████╗         ║
echo  ║  ██╔══██╗██╔══██║██║   ██║██║  ██║██╔══╝  ╚════██║         ║
echo  ║  ██║  ██║██║  ██║╚██████╔╝██████╔╝███████╗███████║         ║
echo  ║  ╚═╝  ╚═╝╚═╝  ╚═╝ ╚═════╝ ╚═════╝ ╚══════╝╚══════╝ ISLAND ║
echo  ╠══════════════════════════════════════════════════════════════╣
echo  ║  网络安全中心 // LAUNCH SEQUENCE INITIATED                   ║
echo  ╚══════════════════════════════════════════════════════════════╝
echo.

:: ── 检查 Python ─────────────────────────────────────────────────────────
echo  [01/04] Checking Python environment...
python --version >nul 2>&1
if errorlevel 1 (
    echo  [ERROR] Python not found. Please install Python 3.8+
    echo          https://www.python.org/downloads/
    pause
    exit /b 1
)
for /f "tokens=*" %%v in ('python --version 2^>^&1') do set PYVER=%%v
echo  [  OK ] %PYVER% detected

:: ── 检查 g++ ────────────────────────────────────────────────────────────
echo  [02/04] Checking C++ compiler...
g++ --version >nul 2>&1
if errorlevel 1 (
    echo  [ WARN] g++ not found — GUI will attempt compilation on first run.
    echo          Recommended: install MinGW-w64 or MSYS2
    set HAVE_GPP=0
) else (
    for /f "tokens=1-4" %%a in ('g++ --version 2^>^&1 ^| findstr /i "g++"') do set GPPVER=%%a %%b %%c %%d
    echo  [  OK ] g++ detected
    set HAVE_GPP=1
)

:: ── 编译 C++ ────────────────────────────────────────────────────────────
echo  [03/04] Compiling C++ backend...
if "%HAVE_GPP%"=="1" (
    if not exist "network_analyzer.exe" (
        g++ -O2 -std=c++17 -static -o network_analyzer.exe network_analyzer.cpp 2>&1
        if errorlevel 1 (
            echo  [ERROR] Compile failed. Check network_analyzer.cpp
            pause
            exit /b 1
        )
        echo  [  OK ] network_analyzer.exe compiled successfully
    ) else (
        echo  [  OK ] network_analyzer.exe already exists, skipping
    )
) else (
    echo  [ SKIP] Skipping manual compile — GUI will handle it
)

:: ── 启动 GUI ────────────────────────────────────────────────────────────
echo  [04/04] Launching tactical GUI...
echo.
echo  ╔══════════════════════════════════════════════════════════════╗
echo  ║  SYSTEM ONLINE  //  LAUNCHING gui_interface.py              ║
echo  ╚══════════════════════════════════════════════════════════════╝
echo.

start "" python gui_interface.py

if errorlevel 1 (
    echo  [ERROR] Failed to launch GUI. Run manually: python gui_interface.py
    pause
    exit /b 1
)

echo  GUI launched. This window will close in 3 seconds...
timeout /t 3 /nobreak >nul
exit /b 0
