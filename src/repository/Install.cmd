@echo off
setlocal DisableDelayedExpansion
cd /d "%~dp0"
if not exist "%~dp0runtime\python.exe" goto source
set "PYTHONHOME="
set "PYTHONPATH="
set "PYTHONNOUSERSITE=1"
set "PYTHONUTF8=1"
call "%~dp0runtime\Scripts\activate.bat"
if errorlevel 1 goto failed
"%~dp0runtime\python.exe" "%~dp0src\tools\desktop_entry.py" %*
goto done
:source
where py >nul 2>nul
if errorlevel 1 goto no_python
py -3 "%~dp0src\tools\desktop_entry.py" %*
goto done
:no_python
echo Download the native Windows release asset, not GitHub's Source code ZIP.
goto failed
:done
set "install_exit=%ERRORLEVEL%"
if "%~1"=="" pause
exit /b %install_exit%
:failed
if "%~1"=="" pause
exit /b 1
