@echo off
setlocal enabledelayedexpansion

set PATH=C:\msys64\mingw64\bin;%PATH%
set CC=gcc.exe
set CFLAGS=-Wall -Wextra -O2 -D_CRT_SECURE_NO_WARNINGS -DWIN32_LEAN_AND_MEAN
set LDFLAGS=-lws2_32 -lpsapi

echo ========================================================
echo  Building Process Restart Watchdog (C / Windows API)
echo ========================================================

if not exist build mkdir build

echo [1/8] Compiling core modules...
"%CC%" %CFLAGS% -c src/logger.c -o build/logger.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c src/config.c -o build/config.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c src/process.c -o build/process.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c src/backoff.c -o build/backoff.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c src/health.c -o build/health.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c src/resource_monitor.c -o build/resource_monitor.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c src/pipe_server.c -o build/pipe_server.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c src/watchdog.c -o build/watchdog.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c src/main.c -o build/main.o
if errorlevel 1 goto error

echo [2/8] Linking watchdog.exe (CLI Core)...
"%CC%" %CFLAGS% build/logger.o build/config.o build/process.o build/backoff.o build/health.o build/resource_monitor.o build/pipe_server.o build/watchdog.o build/main.o -o watchdog.exe %LDFLAGS%
if errorlevel 1 goto error

echo [3/8] Compiling GUI modules...
"%CC%" %CFLAGS% -c src/gui/gui_pipe.c -o build/gui_pipe.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c src/gui/gui_window.c -o build/gui_window.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c src/gui/gui_main.c -o build/gui_main.o
if errorlevel 1 goto error

echo [4/8] Linking watchdog_gui.exe (Win32 GUI Panel)...
"%CC%" %CFLAGS% build/gui_pipe.o build/gui_window.o build/gui_main.o -o watchdog_gui.exe %LDFLAGS% -lgdi32 -lcomctl32 -mwindows
if errorlevel 1 goto error

echo [5/8] Compiling test helpers...
"%CC%" %CFLAGS% tests/helpers/crash_program.c -o crash_program.exe
if errorlevel 1 goto error
"%CC%" %CFLAGS% tests/helpers/hang_program.c -o hang_program.exe
if errorlevel 1 goto error
"%CC%" %CFLAGS% tests/helpers/normal_program.c -o normal_program.exe
if errorlevel 1 goto error
"%CC%" %CFLAGS% tests/helpers/slow_program.c -o slow_program.exe
if errorlevel 1 goto error
"%CC%" %CFLAGS% tests/helpers/cpu_hog.c -o cpu_hog.exe
if errorlevel 1 goto error

echo [6/8] Compiling and linking test_runner.exe...
"%CC%" %CFLAGS% -c tests/test_runner.c -o build/test_runner.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c tests/test_config.c -o build/test_config.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c tests/test_logger.c -o build/test_logger.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c tests/test_backoff.c -o build/test_backoff.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c tests/test_process.c -o build/test_process.o
if errorlevel 1 goto error
"%CC%" %CFLAGS% -c tests/test_watchdog.c -o build/test_watchdog.o
if errorlevel 1 goto error

"%CC%" %CFLAGS% build/test_runner.o build/test_config.o build/test_logger.o build/test_backoff.o build/test_process.o build/test_watchdog.o build/logger.o build/config.o build/process.o build/backoff.o build/health.o build/resource_monitor.o build/pipe_server.o build/watchdog.o -o test_runner.exe %LDFLAGS%
if errorlevel 1 goto error

echo ========================================================
echo  BUILD SUCCESSFUL!
echo    - watchdog.exe (CLI supervisor)
echo    - watchdog_gui.exe (Win32 GUI control panel)
echo    - test_runner.exe (Unit/integration test runner)
echo    - Test helpers: crash_program, hang_program, normal_program, slow_program, cpu_hog
echo ========================================================
goto end

:error
echo [ERROR] Build failed. Please check compiler errors above.
exit /b 1

:end
