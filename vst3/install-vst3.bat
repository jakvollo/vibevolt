@echo off
setlocal
set "VV_SRC=%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ErrorActionPreference='Stop';" ^
  "$src=$env:VV_SRC.TrimEnd('\');" ^
  "$vstSrc=Join-Path $src 'VibeVolt.vst3';" ^
  "if (-not (Test-Path -LiteralPath $vstSrc)) { throw ('VibeVolt.vst3 not found in: ' + $src) };" ^
  "$commonDir = if ($env:CommonProgramFiles) { $env:CommonProgramFiles } else { Join-Path $env:ProgramFiles 'Common Files' };" ^
  "$sysDir = Join-Path $commonDir 'VST3';" ^
  "$sysDst = Join-Path $sysDir 'VibeVolt.vst3';" ^
  "$installed = $false;" ^
  "try {" ^
  "  New-Item -ItemType Directory -Force -Path $sysDir -ErrorAction Stop | Out-Null;" ^
  "  Copy-Item -LiteralPath $vstSrc -Destination $sysDst -Recurse -Force -ErrorAction Stop;" ^
  "  Write-Host ('Installed VST3: ' + $sysDst) -ForegroundColor Green;" ^
  "  $installed = $true;" ^
  "} catch {" ^
  "  try {" ^
  "    $q=[string][char]39;" ^
  "    $s=$vstSrc.Replace($q,$q+$q); $d=$sysDir.Replace($q,$q+$q); $t=$sysDst.Replace($q,$q+$q);" ^
  "    $cmd='New-Item -ItemType Directory -Force -Path '+$q+$d+$q+' | Out-Null; Copy-Item -LiteralPath '+$q+$s+$q+' -Destination '+$q+$t+$q+' -Recurse -Force';" ^
  "    $enc=[Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($cmd));" ^
  "    $p = Start-Process powershell -Verb RunAs -PassThru -Wait -ArgumentList '-NoProfile','-EncodedCommand',$enc;" ^
  "    if ($p -and $p.ExitCode -eq 0 -and (Test-Path -LiteralPath $sysDst)) { Write-Host ('Installed VST3 (Admin): ' + $sysDst) -ForegroundColor Green; $installed = $true }" ^
  "  } catch {}" ^
  "};" ^
  "if (-not $installed) {" ^
  "  $usrDir = Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3';" ^
  "  New-Item -ItemType Directory -Force -Path $usrDir | Out-Null;" ^
  "  $usrDst = Join-Path $usrDir 'VibeVolt.vst3';" ^
  "  Copy-Item -LiteralPath $vstSrc -Destination $usrDst -Recurse -Force;" ^
  "  Write-Host ('Installed VST3 (User): ' + $usrDst) -ForegroundColor Green;" ^
  "};" ^
  "$docs = [Environment]::GetFolderPath('MyDocuments');" ^
  "$vvBase = Join-Path $docs 'VibeVolt';" ^
  "$presetsRoot = Join-Path $vvBase 'presets';" ^
  "$themesRoot = Join-Path $vvBase 'themes';" ^
  "$dirs = @($vvBase, $presetsRoot, $themesRoot, (Join-Path $themesRoot 'packs'), (Join-Path $themesRoot 'colorthemes'), (Join-Path $themesRoot 'layouts'));" ^
  "$insts = @('modelv','vp8000','mvs20','profit5','vuno106','ovxa','shlol','xd7','carp2600','d808','d909','leandrum','xpanda','vdsv','strina','wc259');" ^
  "foreach ($id in $insts) { $dirs += (Join-Path $presetsRoot $id) };" ^
  "foreach ($dir in $dirs) { if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null } };" ^
  "Write-Host ('External presets folder : ' + $presetsRoot) -ForegroundColor Cyan;" ^
  "Write-Host ('External themes folder  : ' + (Join-Path $themesRoot 'packs')) -ForegroundColor Cyan"
echo.
pause

