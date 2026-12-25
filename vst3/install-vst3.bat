@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "suffix="
set "src=%~dp0"
set "sys=%CommonProgramFiles%\VST3"
set "usr=%LOCALAPPDATA%\Programs\Common\VST3"
set "docs=%USERPROFILE%\Documents"
if defined VV_TEST_ROOT (
  set "sys=%VV_TEST_ROOT%\VST3"
  set "docs=%VV_TEST_ROOT%"
)
if not exist "%src%VibeVolt.vst3" goto missing
rem Relaunch as administrator. Test runs (VV_TEST_ROOT) stay unelevated.
if defined VV_TEST_ROOT goto admin_ok
fltmc >nul 2>&1
if not errorlevel 1 goto admin_ok
set "VV_SELF=%~f0"
set "VV_ARG=%~1"
powershell.exe -NoProfile -Command "$q=[char]34; try { $p=Start-Process -FilePath $env:ComSpec -ArgumentList ('/d /c '+$q+$q+$env:VV_SELF+$q+' '+$env:VV_ARG+$q) -Verb RunAs -Wait -PassThru; exit $p.ExitCode } catch { exit 1223 }"
set "rc=%errorlevel%"
if not "%rc%"=="1223" exit /b %rc%
echo Administrator rights are required. Run again and accept the UAC prompt.
goto stop
:admin_ok
set "dst=%sys%"
if not defined VV_TEST_ROOT if exist "%usr%\VibeVolt.vst3" if not exist "%sys%\VibeVolt.vst3" set "dst=%usr%"
if exist "%dst%\VibeVolt.vst3\*" goto fail
call :stage
if not errorlevel 1 goto install
call :clean
if defined VV_TEST_ROOT goto fail
if exist "%sys%\VibeVolt.vst3" goto fail
set "dst=%usr%"
call :stage
if errorlevel 1 goto fail
:install
call :publish VibeVolt.vst3
if errorlevel 1 goto fail
echo Installed VibeVolt in "%dst%"
if not defined VV_TEST_ROOT if exist "%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" (
  for /f "delims=" %%D in ('powershell.exe -NoProfile -Command "[Environment]::GetFolderPath('MyDocuments')"') do set "docs=%%D"
)
for %%D in (presets themes\packs themes\colorthemes themes\layouts) do if not exist "%docs%\VibeVolt\%%D" mkdir "%docs%\VibeVolt\%%D"
if /I not "%~1"=="/quiet" pause
exit /b 0

:stage
if not exist "%dst%" mkdir "%dst%"
if not exist "%dst%" exit /b 1
set "suffix=.vv-%RANDOM%-%RANDOM%.tmp"
call :prepare VibeVolt.vst3
if errorlevel 1 exit /b 1
exit /b 0

:prepare
if exist "%dst%\%1\*" exit /b 1
copy /v /y /b "%src%%1" "%dst%\%1%suffix%" >nul
if errorlevel 1 exit /b 1
for %%A in ("%src%%1") do for %%B in ("%dst%\%1%suffix%") do if not "%%~zA"=="%%~zB" exit /b 1
exit /b 0

:publish
move /y "%dst%\%1%suffix%" "%dst%\%1" >nul
if errorlevel 1 exit /b 1
for %%A in ("%src%%1") do for %%B in ("%dst%\%1") do if not "%%~zA"=="%%~zB" exit /b 1
exit /b 0

:missing
echo Missing VST3 file. Extract the entire ZIP first.
goto stop
:clean
if defined suffix for %%F in (VibeVolt.vst3) do if exist "%dst%\%%F%suffix%" del /q "%dst%\%%F%suffix%"
exit /b 0

:fail
call :clean
echo Installation incomplete. Close the DAW and retry.
:stop
if /I not "%~1"=="/quiet" pause
exit /b 1
