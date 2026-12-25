@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Relaunch as administrator.
fltmc >nul 2>&1
if not errorlevel 1 goto admin_ok
set "VV_SELF=%~f0"
set "VV_ARG=%~1"
powershell.exe -NoProfile -Command "$q=[char]34; try { $p=Start-Process -FilePath $env:ComSpec -ArgumentList ('/d /c '+$q+$q+$env:VV_SELF+$q+' '+$env:VV_ARG+$q) -Verb RunAs -Wait -PassThru; exit $p.ExitCode } catch { exit 1223 }"
set "rc=%errorlevel%"
if not "%rc%"=="1223" exit /b %rc%
echo Wymagane uprawnienia administratora. Uruchom ponownie i zaakceptuj monit UAC.
pause
exit /b 1
:admin_ok
set "VV_SRC=%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $src=$env:VV_SRC.TrimEnd('\'); $docs=[Environment]::GetFolderPath('MyDocuments'); $base=Join-Path $docs 'VibeVolt'; $appDst=Join-Path $base 'app'; $thmDst=Join-Path $base 'themes'; New-Item -ItemType Directory -Force -Path $appDst, $thmDst | Out-Null; Copy-Item -Path (Join-Path $src 'app\*') -Destination $appDst -Recurse -Force; if (Test-Path (Join-Path $src 'themes')) { Copy-Item -Path (Join-Path $src 'themes\*') -Destination $thmDst -Recurse -Force }; Write-Host ('Zainstalowano app i themes VibeVolt w: ' + $base) -ForegroundColor Green; Write-Host 'Twoje presety w presets\ pozostaly nienaruszone.' -ForegroundColor Cyan"
echo.
pause
