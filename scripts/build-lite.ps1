$ErrorActionPreference='Stop'
# npm runs this in Windows PowerShell 5.1; when started from a PowerShell 7 terminal it inherits
# PowerShell 7 module paths (incl. the Microsoft Store install) and loads incompatible
# Expand-/Compress-Archive. Keep only the Windows PowerShell module folders.
if($PSVersionTable.PSVersion.Major -lt 6){$env:PSModulePath=(($env:PSModulePath -split ';')|Where-Object{$_ -match 'WindowsPowerShell'}) -join ';'}
$repoRoot=Resolve-Path (Join-Path $PSScriptRoot '..')
$webView2Version='1.0.4370.26'
$sdk=Join-Path $env:USERPROFILE ".nuget\packages\microsoft.web.webview2\$webView2Version"
if(-not(Test-Path (Join-Path $sdk 'lib\net462\Microsoft.Web.WebView2.Core.dll'))){
  # Download the pinned WebView2 SDK from nuget.org when it isn't already cached.
  $sdk=Join-Path $repoRoot "build-cache\webview2-sdk-$webView2Version"
  if(-not(Test-Path (Join-Path $sdk 'lib\net462\Microsoft.Web.WebView2.Core.dll'))){
    New-Item -ItemType Directory -Force (Join-Path $repoRoot 'build-cache') | Out-Null
    $package=Join-Path $repoRoot "build-cache\microsoft.web.webview2.$webView2Version.zip"
    Invoke-WebRequest "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$webView2Version/microsoft.web.webview2.$webView2Version.nupkg" -OutFile $package
    Expand-Archive $package $sdk -Force
  }
}
$lib=Join-Path $sdk 'lib\net462'
$loader=Join-Path $sdk 'runtimes\win-x64\native\WebView2Loader.dll'
$csc='C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe'
foreach($required in @($csc,(Join-Path $lib 'Microsoft.Web.WebView2.Core.dll'),(Join-Path $lib 'Microsoft.Web.WebView2.WinForms.dll'),$loader)){if(-not(Test-Path $required)){throw "Missing dependency: $required"}}
$stage=Join-Path $repoRoot 'dist\lite-stage'
if(Test-Path $stage){Remove-Item $stage -Recurse -Force}
New-Item -ItemType Directory -Force $stage | Out-Null
& $csc /nologo /target:winexe /optimize+ /out:"$stage\Silly Rabbit Music Player Lite.exe" /reference:System.dll /reference:System.Drawing.dll /reference:System.Windows.Forms.dll /reference:System.Net.Http.dll /reference:"$lib\Microsoft.Web.WebView2.Core.dll" /reference:"$lib\Microsoft.Web.WebView2.WinForms.dll" /resource:"$repoRoot\full\src\shared\site-controls.js",SiteControls.js "$repoRoot\lite\Program.cs"
if($LASTEXITCODE -ne 0){throw 'Lite compilation failed'}
Copy-Item "$lib\Microsoft.Web.WebView2.Core.dll","$lib\Microsoft.Web.WebView2.WinForms.dll",$loader,"$repoRoot\lite\README.md","$repoRoot\LICENSE.md","$repoRoot\THIRD-PARTY-NOTICES.md","$repoRoot\lite\legal\LICENSE.webview2.txt","$repoRoot\lite\legal\NOTICE.webview2.txt" $stage -Force
$zip=Join-Path $repoRoot 'dist\Silly-Rabbit-Music-Player-Lite-2.0.0-Windows-x64.zip'
Compress-Archive -Path "$stage\*" -DestinationPath $zip -Force
