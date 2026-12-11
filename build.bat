@echo off
setlocal
set "TARGET=%~1"
if "%TARGET%"=="" set "TARGET=all"
if not "%TARGET%"=="all" if not "%TARGET%"=="core" if not "%TARGET%"=="gui" if not "%TARGET%"=="tests" if not "%TARGET%"=="clean" (
  echo Usage: build.bat [all^|core^|gui^|tests^|clean]
  exit /b 2
)
pushd "%~dp0"
if errorlevel 1 exit /b 1
where make >nul 2>nul
if not errorlevel 1 goto use_make
if "%TARGET%"=="clean" goto direct_clean
where gcc >nul 2>nul
if errorlevel 1 (
  echo Neither GNU Make nor GCC was found. Install MinGW-w64 or MSYS2 and add its bin directories to PATH.
  set "RESULT=127"
  goto done
)
if not exist build mkdir build
if errorlevel 1 (
  set "RESULT=1"
  goto done
)
if "%TARGET%"=="core" goto direct_core
if "%TARGET%"=="gui" goto direct_gui
if "%TARGET%"=="tests" goto direct_tests
call :build_core
if errorlevel 1 goto direct_fail
call :build_gui
if errorlevel 1 goto direct_fail
call :build_tests
if errorlevel 1 goto direct_fail
call :run_tests
set "RESULT=%ERRORLEVEL%"
goto done

:direct_core
call :build_core
set "RESULT=%ERRORLEVEL%"
goto done

:direct_gui
call :build_gui
set "RESULT=%ERRORLEVEL%"
goto done

:direct_tests
call :build_core
if errorlevel 1 goto direct_fail
call :build_tests
if errorlevel 1 goto direct_fail
call :run_tests
set "RESULT=%ERRORLEVEL%"
goto done

:direct_fail
set "RESULT=1"
goto done

:direct_clean
rmdir /s /q build 2>nul
if not exist build goto direct_clean_done
set "RESULT=%ERRORLEVEL%"
goto done

:direct_clean_done
set "RESULT=0"
goto done

:use_make
make %TARGET%
set "RESULT=%ERRORLEVEL%"
goto done

:build_core
gcc -std=c99 -Wall -Wextra -Isrc src\main.c src\config.c src\logger.c src\process.c src\backoff.c src\resource_monitor.c src\health.c src\pipe_server.c src\watchdog.c -o build\watchdog.exe -lpsapi -lws2_32 -lm
exit /b %ERRORLEVEL%

:build_gui
gcc -std=c99 -Wall -Wextra -Isrc -mwindows src\gui\gui_main.c src\gui\gui_window.c src\gui\gui_pipe.c src\config.c src\logger.c src\process.c src\backoff.c src\resource_monitor.c src\health.c src\pipe_server.c src\watchdog.c -o build\watchdog-gui.exe -lpsapi -lws2_32 -lgdi32 -luser32 -lcomctl32 -lcomdlg32 -lm
exit /b %ERRORLEVEL%

:build_tests
gcc -std=c99 -Wall -Wextra -Isrc -Itests tests\test_runner.c tests\test_backoff.c tests\test_config.c tests\test_resource_monitor.c tests\test_integration.c src\backoff.c src\config.c src\resource_monitor.c src\gui\gui_pipe.c -o build\tests.exe -lpsapi -lws2_32 -lm
if errorlevel 1 exit /b 1
gcc -std=c99 -Wall -Wextra tests\dummy_target.c -o build\dummy_target.exe -lgdi32 -luser32
exit /b %ERRORLEVEL%

:run_tests
build\tests.exe
exit /b %ERRORLEVEL%

:done
popd
exit /b %RESULT%
