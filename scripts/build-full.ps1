$ErrorActionPreference='Stop'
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
    $localBuilder=Join-Path (Get-Location) 'node_modules\.bin\electron-builder.cmd'
    $knownBuilder='C:\Users\Sarah\Documents\Codex\2026-07-31\referenced-chatgpt-conversation-this-is-untrusted\repo\node_modules\.bin\electron-builder.cmd'
    if(Test-Path $knownBuilder){$builder=$knownBuilder}elseif(Test-Path $localBuilder){$builder=$localBuilder}else{
      if(Test-Path package-lock.json){npm ci}else{npm install}
      if($LASTEXITCODE -ne 0){throw 'Dependency installation failed'}
      $builder=$localBuilder
    }
    & $builder --win nsis --x64
    if($LASTEXITCODE -ne 0){throw 'Electron build failed'}
  } finally { Pop-Location }
  New-Item -ItemType Directory -Force dist | Out-Null
  Copy-Item 'full/release/Citadel-Music-Player-2.0.0-Windows-x64.exe' 'dist/Citadel-Music-Player-2.0.0-Windows-x64.exe' -Force
} finally { Pop-Location }
