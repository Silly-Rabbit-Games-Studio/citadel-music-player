$ErrorActionPreference='Stop'
# npm runs this in Windows PowerShell 5.1; when started from a PowerShell 7 terminal it inherits
# PowerShell 7 module paths (incl. the Microsoft Store install) and loads incompatible
# Expand-/Compress-Archive. Keep only the Windows PowerShell module folders.
if($PSVersionTable.PSVersion.Major -lt 6){$env:PSModulePath=(($env:PSModulePath -split ';')|Where-Object{$_ -match 'WindowsPowerShell'}) -join ';'}
$repoRoot=Resolve-Path (Join-Path $PSScriptRoot '..')
Push-Location $repoRoot
try {
  npm test
  if($LASTEXITCODE -ne 0){throw 'Tests failed'}
  node --check full/src/main.js
  node --check full/src/preload.js
  node --check full/src/renderer/player.js
  Push-Location full
  try {
    # Always build with this project's own pinned Electron/electron-builder (package-lock.json).
    if(Test-Path package-lock.json){npm ci}else{npm install}
    if($LASTEXITCODE -ne 0){throw 'Dependency installation failed'}
    $builder=Join-Path (Get-Location) 'node_modules\.bin\electron-builder.cmd'
    & $builder --win nsis --x64
    if($LASTEXITCODE -ne 0){throw 'Electron build failed'}
  } finally { Pop-Location }
  New-Item -ItemType Directory -Force dist | Out-Null
  Copy-Item 'full/release/Silly-Rabbit-Music-Player-2.0.0-Windows-x64.exe' 'dist/Silly-Rabbit-Music-Player-2.0.0-Windows-x64.exe' -Force
} finally { Pop-Location }
