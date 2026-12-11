$ErrorActionPreference='Stop'
# npm runs this in Windows PowerShell 5.1; when started from a PowerShell 7 terminal it inherits
# PowerShell 7 module paths (incl. the Microsoft Store install) and loads incompatible
# Expand-/Compress-Archive. Keep only the Windows PowerShell module folders.
if($PSVersionTable.PSVersion.Major -lt 6){$env:PSModulePath=(($env:PSModulePath -split ';')|Where-Object{$_ -match 'WindowsPowerShell'}) -join ';'}
$repoRoot=Resolve-Path (Join-Path $PSScriptRoot '..')
$full=Join-Path $repoRoot 'dist\Silly-Rabbit-Music-Player-2.0.0-Windows-x64.exe'
$lite=Join-Path $repoRoot 'dist\Silly-Rabbit-Music-Player-Lite-2.0.0-Windows-x64.zip'
foreach($artifact in @($full,$lite)){if(-not(Test-Path $artifact)){throw "Missing artifact: $artifact"};if((Get-Item $artifact).Length -lt 1000){throw "Artifact is unexpectedly small: $artifact"}}
$verify=Join-Path $env:TEMP ('citadel-verify-'+[guid]::NewGuid().ToString('N'))
Expand-Archive $lite $verify
foreach($name in @('Silly Rabbit Music Player Lite.exe','Microsoft.Web.WebView2.Core.dll','Microsoft.Web.WebView2.WinForms.dll','WebView2Loader.dll','README.md','LICENSE.md','THIRD-PARTY-NOTICES.md','LICENSE.webview2.txt','NOTICE.webview2.txt')){if(-not(Test-Path(Join-Path $verify $name))){throw "Lite ZIP missing $name"}}
$unpacked=Join-Path $repoRoot 'full\release\win-unpacked'
foreach($name in @('LICENSE.electron.txt','LICENSES.chromium.html')){if(-not(Test-Path(Join-Path $unpacked $name))){throw "Full build missing $name"}}
$tracked=git -C $repoRoot ls-files
$bad=$tracked|Where-Object{$_ -match '(^|/)(Cookies|Profile|EdgeProfile)(/|$)|\.(pfx|p12|key)$'}
if($bad){throw "Sensitive or profile paths are tracked: $($bad -join ', ')"}
Remove-Item $verify -Recurse -Force
Write-Host 'Silly Rabbit Music Player release verification passed.'
