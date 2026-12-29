@echo off
setlocal
where py.exe >nul 2>&1
if errorlevel 1 (
    echo Harmonic Thread needs Python 3.9 or later with the Python launcher.
    if "%~1"=="" pause
    exit /b 1
)
py -3 -I "%~dp0harmonic_thread_update.py" %*
set "result=%ERRORLEVEL%"
if "%~1"=="" pause
exit /b %result%
