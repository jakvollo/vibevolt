@echo off
setlocal
set "VV_SRC=%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $src=$env:VV_SRC.TrimEnd('\'); $docs=[Environment]::GetFolderPath('MyDocuments'); $base=Join-Path $docs 'VibeVolt'; $appDst=Join-Path $base 'app'; $thmDst=Join-Path $base 'themes'; New-Item -ItemType Directory -Force -Path $appDst, $thmDst | Out-Null; Copy-Item -Path (Join-Path $src 'app\*') -Destination $appDst -Recurse -Force; if (Test-Path (Join-Path $src 'themes')) { Copy-Item -Path (Join-Path $src 'themes\*') -Destination $thmDst -Recurse -Force }; Write-Host ('Zainstalowano app i themes VibeVolt w: ' + $base) -ForegroundColor Green; Write-Host 'Twoje presety w presets\ pozostaly nienaruszone.' -ForegroundColor Cyan"
echo.
pause
