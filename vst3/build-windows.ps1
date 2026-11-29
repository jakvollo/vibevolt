$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

function Add-ToPathIfExists($dir) {
  if ($dir -and (Test-Path -LiteralPath $dir)) {
    $parts = $env:Path -split ';'
    if ($parts -notcontains $dir) {
      $env:Path = "$dir;$env:Path"
    }
  }
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"

function Resolve-ExistingTool($exeName, $candidateDirs) {
  if (Get-Command $exeName -ErrorAction SilentlyContinue) { return $true }
  foreach ($d in $candidateDirs) {
    if ($d -and (Test-Path -LiteralPath (Join-Path $d "$exeName.exe"))) {
      Add-ToPathIfExists $d
      return $true
    }
  }
  return $false
}

# Collect any Visual Studio bundled CMake bin dirs without modifying any installation
$vsCmakeDirs = @()
if (Test-Path -LiteralPath $vswhere) {
  $vsPaths = & $vswhere -all -products * -property installationPath
  foreach ($p in $vsPaths) {
    $vsCmakeDirs += (Join-Path $p 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin')
  }
}

function Ensure-Tool($exeName, $candidateDirs, $wingetId, $label) {
  if (Resolve-ExistingTool $exeName $candidateDirs) {
    $found = (Get-Command $exeName).Source
    Write-Host "Znaleziono $label : $found" -ForegroundColor DarkGray
    return
  }

  Write-Host "Nie znaleziono $label w PATH ani w standardowych folderach." -ForegroundColor Yellow
  $ans = Read-Host "Czy zainstalowac teraz $label przez winget? [t/N]"
  if ($ans -notmatch '^(t|tak|y|yes)$') {
    throw "Przerwano - brak '$exeName' (zaden istniejacy program nie zostal zmieniony)."
  }

  winget install --id $wingetId -e --accept-package-agreements --accept-source-agreements
  if ($LASTEXITCODE -ne 0) { throw "Instalacja $label ($wingetId) nie powiodla sie." }

  $sys = [System.Environment]::GetEnvironmentVariable('Path', 'Machine')
  $usr = [System.Environment]::GetEnvironmentVariable('Path', 'User')
  $env:Path = (($env:Path, $sys, $usr) -join ';' -split ';' | Where-Object { $_ } | Select-Object -Unique) -join ';'

  if (-not (Resolve-ExistingTool $exeName $candidateDirs)) {
    throw "Zainstalowano $label, ale '$exeName' wymaga nowego okna PowerShell. Otworz nowy PowerShell i uruchom skrypt ponownie."
  }
}

Ensure-Tool 'git' @(
  "$env:ProgramFiles\Git\cmd",
  "${env:ProgramFiles(x86)}\Git\cmd",
  "$env:LocalAppData\Programs\Git\cmd"
) 'Git.Git' 'Git'

Ensure-Tool 'node' @(
  "$env:ProgramFiles\nodejs",
  "${env:ProgramFiles(x86)}\nodejs",
  "$env:LocalAppData\Programs\nodejs"
) 'OpenJS.NodeJS.LTS' 'Node.js'

Ensure-Tool 'cmake' (@(
  "$env:ProgramFiles\CMake\bin",
  "${env:ProgramFiles(x86)}\CMake\bin"
) + $vsCmakeDirs) 'Kitware.CMake' 'CMake'

function Find-ModernVS {
  if (-not (Test-Path -LiteralPath $vswhere)) { return $null }
  return & $vswhere -version '[17.0,)' -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion | Select-Object -First 1
}

$vsVer = Find-ModernVS
if (-not $vsVer) {
  Write-Host 'Wykryto tylko starszy MSVC (np. VS 2019). Silnik QuickJS-ng wymaga C11 atomics z VS 2022+.' -ForegroundColor Yellow
  $ans = Read-Host 'Czy zainstalowac lekkie VS 2022 Build Tools obok VS 2019 (nie nadpisuje VS 2019)? [t/N]'
  if ($ans -notmatch '^(t|tak|y|yes)$') {
    throw 'Przerwano - wymagane narzedzia C++ z VS 2022+ (nic nie zostalo zainstalowane).'
  }
  winget install --id Microsoft.VisualStudio.2022.BuildTools -e --accept-package-agreements --accept-source-agreements --override '--wait --quiet --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended'
  $vsVer = Find-ModernVS
  if (-not $vsVer) {
    throw 'Nie wykryto narzedzi C++ VS 2022+. Otworz nowy PowerShell po zakonczeniu instalatora i uruchom skrypt ponownie.'
  }
}

$major = [int]($vsVer.Split('.')[0])
$generator = if ($major -ge 18) { 'Visual Studio 18 2026' } else { 'Visual Studio 17 2022' }
Write-Host "Uzywam generatora CMake: $generator (MSVC $vsVer)" -ForegroundColor Green

Write-Host '[1/4] Generowanie folderu uruchomieniowego app/ (VibeVolt)...' -ForegroundColor Cyan
if (-not (Test-Path (Join-Path $root 'node_modules'))) {
  npm install
  if ($LASTEXITCODE -ne 0) { throw 'npm install nie powiodlo sie.' }
}
npm run build:vst
if ($LASTEXITCODE -ne 0) { throw 'npm run build:vst nie powiodlo sie.' }

Write-Host '[2/4] Konfiguracja CMake (pierwszy raz pobierze VST3 SDK, QuickJS-ng, JSON, WebView2)...' -ForegroundColor Cyan
cmake -S vst3 -B vst3\build -G $generator -A x64
if ($LASTEXITCODE -ne 0) { throw 'Konfiguracja CMake nie powiodla sie.' }

Write-Host '[3/4] Kompilacja VibeVolt.vst3 (Release x64)...' -ForegroundColor Cyan
cmake --build vst3\build --config Release --target VibeVolt -j
if ($LASTEXITCODE -ne 0) { throw 'Kompilacja CMake nie powiodla sie.' }

$vstOut = Get-ChildItem -Path (Join-Path $root 'vst3\build') -Recurse -Filter 'VibeVolt.vst3' | Select-Object -First 1
if (-not $vstOut) { throw 'Nie znaleziono skompilowanego pliku VibeVolt.vst3 w vst3\build.' }

Write-Host '[4/4] Instalacja VibeVolt.vst3 oraz Documents\VibeVolt\app\...' -ForegroundColor Cyan
$docsDir = [Environment]::GetFolderPath('MyDocuments')
$appDest = Join-Path $docsDir 'VibeVolt\app'
New-Item -ItemType Directory -Force -Path $appDest | Out-Null
Copy-Item -Path (Join-Path $root 'dist-vst\VibeVolt\app\*') -Destination $appDest -Force

$systemVstDir = 'C:\Program Files\Common Files\VST3'
$systemVstTarget = Join-Path $systemVstDir 'VibeVolt.vst3'
$installedPath = $systemVstTarget

try {
  New-Item -ItemType Directory -Force -Path $systemVstDir -ErrorAction Stop | Out-Null
  Copy-Item -LiteralPath $vstOut.FullName -Destination $systemVstTarget -Recurse -Force -ErrorAction Stop
} catch {
  try {
    $srcEsc = $vstOut.FullName.Replace("'", "''")
    $dstEsc = $systemVstTarget.Replace("'", "''")
    $dirEsc = $systemVstDir.Replace("'", "''")
    $cmd = "New-Item -ItemType Directory -Force -Path '$dirEsc' | Out-Null; Copy-Item -LiteralPath '$srcEsc' -Destination '$dstEsc' -Recurse -Force"
    $encodedCmd = [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($cmd))
    Start-Process powershell -Verb RunAs -Wait -ArgumentList '-NoProfile', '-EncodedCommand', $encodedCmd
    if (-not (Test-Path -LiteralPath $systemVstTarget)) {
      throw 'Elevated copy did not create target.'
    }
  } catch {
    $userVstDir = Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3'
    New-Item -ItemType Directory -Force -Path $userVstDir | Out-Null
    $installedPath = Join-Path $userVstDir 'VibeVolt.vst3'
    Copy-Item -LiteralPath $vstOut.FullName -Destination $installedPath -Recurse -Force
  }
}

Write-Host ''
Write-Host 'GOTOWE! VibeVolt zostal skompilowany i zainstalowany:' -ForegroundColor Green
Write-Host "  VST3 : $installedPath"
Write-Host "  App  : $appDest"
Write-Host ''
Write-Host 'W swoim DAW przeskanuj wtyczki VST3 i dodaj VibeVolt.' -ForegroundColor Yellow
