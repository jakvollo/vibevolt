$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

if (-not (Get-Command npm -ErrorAction SilentlyContinue)) {
  foreach ($d in @("$env:ProgramFiles\nodejs", "${env:ProgramFiles(x86)}\nodejs", "$env:LocalAppData\Programs\nodejs")) {
    if (Test-Path -LiteralPath (Join-Path $d 'npm.cmd')) {
      $env:Path = "$d;$env:Path"
      break
    }
  }
}

npm run build:vst
if ($LASTEXITCODE -ne 0) { throw 'npm run build:vst nie powiodlo sie.' }

$docsDir = [Environment]::GetFolderPath('MyDocuments')
$appDest = Join-Path $docsDir 'VibeVolt\app'
$themesDest = Join-Path $docsDir 'VibeVolt\themes'
New-Item -ItemType Directory -Force -Path $appDest | Out-Null
New-Item -ItemType Directory -Force -Path $themesDest | Out-Null
Copy-Item -Path (Join-Path $root 'dist-vst\VibeVolt\app\*') -Destination $appDest -Recurse -Force
if (Test-Path (Join-Path $root 'dist-vst\VibeVolt\themes')) {
  Copy-Item -Path (Join-Path $root 'dist-vst\VibeVolt\themes\*') -Destination $themesDest -Recurse -Force
}

Write-Host "Zaktualizowano foldery app i themes VibeVolt bez rekompilacji C++: $appDest" -ForegroundColor Green
