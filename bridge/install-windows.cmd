@echo off
rem SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
rem Owly bridge setup for Windows. Run it once; it asks before changing anything of yours.
setlocal
title Owly bridge setup
set "DIR=%LOCALAPPDATA%\Owly"
mkdir "%DIR%" 2>nul

rem The bridge itself: from next to this file, from the Owly it came from, or else from the
rem project's release, checked against the checksum published with it.
set "FROM=__OWLY__"
set "RELEASE=%OWLY_RELEASE_URL%"
if not defined RELEASE set "RELEASE=https://github.com/vilaksh01/Owly-Bot/releases/latest/download"
if exist "%~dp0owly.py" (
  copy /y "%~dp0owly.py" "%DIR%\owly.py" >nul
) else if "%FROM:~0,2%"=="__" (
  call :fetchrelease || goto failed
) else (
  curl -fsS -o "%DIR%\owly.py.new" "http://%FROM%/bridge/owly.py" && move /y "%DIR%\owly.py.new" "%DIR%\owly.py" >nul
)
if not exist "%DIR%\owly.py" (
  echo Could not get the bridge. Check your connection, or turn on Wi-Fi on Owly, then run this again.
  goto failed
)

call :findpython
if not defined PY (
  echo Python is needed and was not found.
  choice /m "Install Python now, using winget"
  if errorlevel 2 goto failed
  winget install -e --id Python.Python.3.12 --scope user --accept-source-agreements --accept-package-agreements
  rem This window does not see the new PATH, so look where the installer puts it.
  call :findpython
)
if not defined PY (
  echo Python was not found after installing. Close this window and run this file again.
  goto failed
)

echo Installing...
%PY% -m venv "%DIR%\venv" || goto failed
set "RUN=%DIR%\venv\Scripts\python.exe"
"%RUN%" -m pip install --quiet bleak pyserial || goto failed
rem Lets Owly show what is playing. Not available for every Python version, so failure is fine.
"%RUN%" -m pip install --quiet winsdk >nul 2>&1

rem Downloaded from your Owly, this knows which one is yours; otherwise it looks, and asks.
set "CODE=__CODE__"
if "%CODE:~0,2%"=="__" (
  "%RUN%" "%DIR%\owly.py" device
) else (
  "%RUN%" "%DIR%\owly.py" device %CODE%
)

choice /m "Show Claude Code on Owly (adds hooks to your Claude settings, keeping a backup)"
if not errorlevel 2 "%RUN%" "%DIR%\owly.py" install claude

choice /m "Start the bridge automatically when you sign in"
if errorlevel 2 (
  echo Starting it now. Close that window to stop it.
  start "Owly bridge" "%RUN%" "%DIR%\owly.py" run
) else (
  "%RUN%" "%DIR%\owly.py" autostart
)
echo.
echo Done. Pair Owly in Windows Bluetooth settings if you have not already.
pause
exit /b 0

:failed
echo Setup did not finish.
pause
exit /b 1

:findpython
set "PY="
py -3 -c "import venv" >nul 2>&1 && set "PY=py -3"
if not defined PY python -c "import venv" >nul 2>&1 && set "PY=python"
if not defined PY if exist "%LOCALAPPDATA%\Programs\Python\Python312\python.exe" set PY="%LOCALAPPDATA%\Programs\Python\Python312\python.exe"
exit /b 0

:fetchrelease
curl -fsSL --connect-timeout 15 -o "%DIR%\owly.py.new" "%RELEASE%/owly.py" || exit /b 1
curl -fsSL --connect-timeout 15 -o "%DIR%\owly.py.sha256" "%RELEASE%/owly.py.sha256" || exit /b 1
set "WANT="
for /f "usebackq tokens=1" %%h in ("%DIR%\owly.py.sha256") do if not defined WANT set "WANT=%%h"
set "HAVE="
for /f "skip=1 tokens=*" %%h in ('certutil -hashfile "%DIR%\owly.py.new" SHA256') do if not defined HAVE set "HAVE=%%h"
set "HAVE=%HAVE: =%"
if /i not "%HAVE%"=="%WANT%" (
  del "%DIR%\owly.py.new" "%DIR%\owly.py.sha256"
  echo The download does not match its checksum, so it was not installed.
  exit /b 1
)
move /y "%DIR%\owly.py.new" "%DIR%\owly.py" >nul
del "%DIR%\owly.py.sha256"
exit /b 0
