@echo off
setlocal
pushd "%~dp0"
if errorlevel 1 exit /b 1
where gcc >nul 2>nul
if errorlevel 1 goto failed
gcc --version
if errorlevel 1 goto failed
call build.bat all
if errorlevel 1 goto failed
build\tests.exe
if errorlevel 1 goto failed
echo [OK] ALL BUILDS AND TESTS PASSED - READY FOR VIVA
popd
exit /b 0

:failed
popd
exit /b 1
