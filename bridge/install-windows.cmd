@echo off
rem SPDX-License-Identifier: Apache-2.0
rem SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
rem
rem Sets up the Owly bridge on Windows. Run it once. It asks before it changes anything of yours.
setlocal enableextensions
title Owly bridge setup

rem An Owly fills these in when it hands this file out: its address, and which one it is.
set "OWLY=__OWLY__"
set "CODE=__CODE__"

set "RELEASE=%OWLY_RELEASE_URL%"
if not defined RELEASE set "RELEASE=https://github.com/vilaksh01/Owly-Bot/releases/latest/download"
set "DIR=%LOCALAPPDATA%\Owly"
set "PROGRAM=%DIR%\owly.py"
set "NEW=%DIR%\owly.new"
set "PYTHON=%DIR%\venv\Scripts\python.exe"

if not exist "%DIR%" mkdir "%DIR%"
call :need_python || goto failed
echo Installing...
call :install_program || goto failed
call :install_python_packages || goto failed
call :stop_the_one_before
call :choose_owly

choice /m "Show Claude Code on Owly (adds hooks to your Claude settings, keeping a backup)"
if not errorlevel 2 "%PYTHON%" "%PROGRAM%" install claude

choice /m "Start the bridge automatically when you sign in"
if errorlevel 2 (
  echo Starting it now. Close that window to stop it.
  start "Owly bridge" "%PYTHON%" "%PROGRAM%" run
) else (
  "%PYTHON%" "%PROGRAM%" autostart
)
echo.
echo Done. Pair Owly in Windows Bluetooth settings if you have not already.
pause
exit /b 0

:failed
echo Setup did not finish.
pause
exit /b 1


rem ---- Python: the one that is here, or a new one if you agree
:need_python
call :find_python
if defined FOUND exit /b 0
echo Python is needed and was not found.
choice /m "Install Python now, using winget"
if errorlevel 2 exit /b 1
winget install -e --id Python.Python.3.12 --scope user --accept-source-agreements --accept-package-agreements
rem This window does not see the new PATH, so :find_python also looks where the installer puts it.
call :find_python
if defined FOUND exit /b 0
echo Python was not found after installing. Close this window and run this file again.
exit /b 1

:find_python
set "FOUND="
py -3 -c "import venv" >nul 2>&1 && set "FOUND=py -3" && exit /b 0
python -c "import venv" >nul 2>&1 && set "FOUND=python" && exit /b 0
set "USUAL=%LOCALAPPDATA%\Programs\Python\Python312\python.exe"
if exist "%USUAL%" set FOUND="%USUAL%"
exit /b 0


rem ---- the bridge: from this folder, from the Owly this file came from, or from the project's release
:install_program
if exist "%NEW%" del "%NEW%"
call :get_program
if errorlevel 1 (
  if exist "%NEW%" del "%NEW%"
  exit /b 1
)
rem Only now, so that a failed download leaves what you had.
move /y "%NEW%" "%PROGRAM%" >nul
exit /b %errorlevel%

:get_program
if exist "%~dp0pack.py" (
  %FOUND% "%~dp0pack.py" "%NEW%"
  exit /b
)
if exist "%~dp0owly.py" (
  copy /y "%~dp0owly.py" "%NEW%" >nul
  exit /b
)
if "%OWLY:~0,2%"=="__" goto get_release
curl -fsS --connect-timeout 15 -o "%NEW%" "http://%OWLY%/bridge/owly.py" && exit /b 0
echo Could not get the bridge. Turn on Wi-Fi on Owly, then run this again.
exit /b 1

:get_release
curl -fsSL --connect-timeout 15 -o "%NEW%" "%RELEASE%/owly.py" || goto no_download
curl -fsSL --connect-timeout 15 -o "%NEW%.sha256" "%RELEASE%/owly.py.sha256" || goto no_download
set "WANT="
for /f "usebackq tokens=1" %%h in ("%NEW%.sha256") do if not defined WANT set "WANT=%%h"
del "%NEW%.sha256"
set "HAVE="
for /f "skip=1 tokens=*" %%h in ('certutil -hashfile "%NEW%" SHA256') do if not defined HAVE set "HAVE=%%h"
set "HAVE=%HAVE: =%"
if defined WANT if /i "%HAVE%"=="%WANT%" exit /b 0
echo The download does not match its checksum, so it was not installed.
exit /b 1

:no_download
echo Could not download the bridge. Check your connection and run this again.
exit /b 1


:install_python_packages
%FOUND% -m venv "%DIR%\venv" || exit /b 1
"%PYTHON%" -m pip install --quiet bleak pyserial || exit /b 1
rem Lets Owly show what is playing. The rest works without it, so never build it from source, which takes many minutes.
"%PYTHON%" -m pip install --quiet --only-binary=:all: winrt-Windows.Media winrt-Windows.Media.Control >nul 2>&1
exit /b 0

:stop_the_one_before
rem It would keep the link to Owly, and go on running the old program. PowerShell reads its path from PROGRAM.
powershell -NoProfile -Command "Get-CimInstance Win32_Process | Where-Object { $_.Name -like 'python*' -and $_.CommandLine -match ('^.*' + [regex]::Escape($env:PROGRAM) + '\W+run\s*$') } | ForEach-Object { Stop-Process -Force -Id $_.ProcessId }" >nul 2>&1
exit /b 0

:choose_owly
rem Without a code it looks for one, and asks if there are several.
if "%CODE:~0,2%"=="__" (
  "%PYTHON%" "%PROGRAM%" device
) else (
  "%PYTHON%" "%PROGRAM%" device %CODE%
)
exit /b 0
