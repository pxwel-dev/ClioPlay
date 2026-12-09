@echo off
setlocal DisableDelayedExpansion
set "CP_PY="
cd /d "%~dp0"
set "PYTHONHOME="
set "PYTHONPATH="
set "PYTHONNOUSERSITE=1"
set "PYTHONUTF8=1"
if defined CLIOPLAY_PYTHON goto explicit
if defined CONDA_PREFIX if exist "%CONDA_PREFIX%\python.exe" set "CP_PY=%CONDA_PREFIX%\python.exe"
if defined CP_PY goto probe
for %%P in ("%USERPROFILE%\miniforge3\python.exe" "%LOCALAPPDATA%\miniforge3\python.exe" "%USERPROFILE%\miniconda3\python.exe" "%USERPROFILE%\anaconda3\python.exe" "%ProgramData%\miniforge3\python.exe" "%ProgramData%\miniconda3\python.exe") do if not defined CP_PY if exist "%%~P" set "CP_PY=%%~P"
if defined CP_PY goto probe
where py >nul 2>nul
if errorlevel 1 goto python_path
py -3 -c "import sys; assert sys.version_info >= (3,11)" >nul 2>nul
if errorlevel 1 goto python_path
py -3 "%~dp0src\tools\desktop_entry.py" %*
goto done
:python_path
where python >nul 2>nul
if errorlevel 1 goto no_python
set "CP_PY=python"
goto probe
:explicit
set "CP_PY=%CLIOPLAY_PYTHON%"
:probe
for %%I in ("%CP_PY%") do if exist "%%~dpIconda-meta\history" set "PATH=%%~dpI;%%~dpILibrary\bin;%%~dpIScripts;%%~dpIbin;%PATH%"
"%CP_PY%" -c "import sys; assert sys.version_info >= (3,11)" >nul 2>nul
if errorlevel 1 goto no_python
"%CP_PY%" "%~dp0src\tools\desktop_entry.py" %*
goto done
:no_python
echo Install Miniforge or Python 3.11+ first, then reopen ClioPlay.
echo https://github.com/conda-forge/miniforge/releases/latest
echo If installed in a custom location, open the Miniforge Prompt and run Install.cmd.
if "%~1"=="" pause
exit /b 1
:done
set "install_exit=%ERRORLEVEL%"
if "%~1"=="" pause
exit /b %install_exit%
