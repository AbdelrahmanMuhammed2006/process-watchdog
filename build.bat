@echo off
setlocal
set "TARGET=%~1"
if "%TARGET%"=="" set "TARGET=all"
if not "%TARGET%"=="all" if not "%TARGET%"=="core" if not "%TARGET%"=="gui" if not "%TARGET%"=="tests" if not "%TARGET%"=="clean" (
  echo Usage: build.bat [all^|core^|gui^|tests^|clean]
  exit /b 2
)
where mingw32-make >nul 2>nul
if errorlevel 1 (
  where make >nul 2>nul
  if errorlevel 1 (
    echo GNU Make was not found. Install MinGW-w64 and add mingw32-make to PATH.
    exit /b 127
  )
  make %TARGET%
) else (
  mingw32-make %TARGET%
)
set "RESULT=%ERRORLEVEL%"
exit /b %RESULT%
