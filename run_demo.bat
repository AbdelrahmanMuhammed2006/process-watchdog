@echo off
setlocal
cd /d "%~dp0"

:menu
cls
echo ========================================================
echo       Process Restart Watchdog - Demonstration Menu
echo ========================================================
echo  [1] Run All 63 Automated Tests (test_runner.exe)
echo  [2] Watchdog Supervising Crashing Process (CLI Demo)
echo  [3] Watchdog Supervising Normal Process (CLI Demo)
echo  [4] Launch Native Win32 GUI Control Panel (watchdog_gui.exe)
echo  [5] Rebuild Entire Project (build.bat)
echo  [6] View Real-Time Watchdog Log (watchdog.log)
echo  [7] Exit
echo ========================================================
set /p choice="Enter your choice [1-7]: "

if "%choice%"=="1" goto run_tests
if "%choice%"=="2" goto run_crash_demo
if "%choice%"=="3" goto run_normal_demo
if "%choice%"=="4" goto run_gui
if "%choice%"=="5" goto run_build
if "%choice%"=="6" goto view_log
if "%choice%"=="7" goto end

echo Invalid selection. Please try again.
pause
goto menu

:run_tests
cls
echo Running automated test suite...
if not exist test_runner.exe call build.bat
test_runner.exe
echo.
pause
goto menu

:run_crash_demo
cls
echo ------------------------------------------------------------
echo  Supervising crash_program.exe (Max Restarts: 3, Delay: 500ms)
echo  Observe the exponential backoff, jitter, and recovery!
echo ------------------------------------------------------------
if not exist watchdog.exe call build.bat
watchdog.exe --command "crash_program.exe" --max-restarts 3 --delay 500
echo.
pause
goto menu

:run_normal_demo
cls
echo ------------------------------------------------------------
echo  Supervising normal_program.exe (Runs for 2s, exits code 0)
echo  Watchdog should detect clean exit and stop without restart.
echo ------------------------------------------------------------
if not exist watchdog.exe call build.bat
watchdog.exe --command "normal_program.exe" --args "2"
echo.
pause
goto menu

:run_gui
cls
echo Launching Win32 GUI Control Panel...
if not exist watchdog_gui.exe call build.bat
start watchdog_gui.exe
echo GUI launched in background.
echo You can type 'crash_program.exe' in the Command box and click [Start Watchdog].
pause
goto menu

:run_build
cls
call build.bat
pause
goto menu

:view_log
cls
if exist watchdog.log (
    type watchdog.log
) else (
    echo No watchdog.log file found yet. Run a demo first!
)
echo.
pause
goto menu

:end
echo Exiting Process Restart Watchdog.
