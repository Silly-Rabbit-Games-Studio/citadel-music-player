$ErrorActionPreference='Stop'
$repoRoot=Resolve-Path (Join-Path $PSScriptRoot '..')
$nugetSdk=Join-Path $env:USERPROFILE '.nuget\packages\microsoft.web.webview2\1.0.4078.44'
$sdk=$nugetSdk
$lib=Join-Path $sdk 'lib\net462'
$loader=Join-Path $sdk 'runtimes\win-x64\native\WebView2Loader.dll'
$csc='C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe'
foreach($required in @($csc,(Join-Path $lib 'Microsoft.Web.WebView2.Core.dll'),(Join-Path $lib 'Microsoft.Web.WebView2.WinForms.dll'),$loader)){if(-not(Test-Path $required)){throw "Missing dependency: $required"}}
$stage=Join-Path $repoRoot 'dist\lite-stage'
New-Item -ItemType Directory -Force $stage | Out-Null
& $csc /nologo /target:winexe /optimize+ /out:"$stage\Stilly Rabbit Studios Music Player Lite.exe" /reference:System.dll /reference:System.Drawing.dll /reference:System.Windows.Forms.dll /reference:System.Net.Http.dll /reference:"$lib\Microsoft.Web.WebView2.Core.dll" /reference:"$lib\Microsoft.Web.WebView2.WinForms.dll" "$repoRoot\lite\Program.cs"
if($LASTEXITCODE -ne 0){throw 'Lite compilation failed'}
Copy-Item "$lib\Microsoft.Web.WebView2.Core.dll","$lib\Microsoft.Web.WebView2.WinForms.dll",$loader,"$repoRoot\lite\README.md","$repoRoot\LICENSE.md","$repoRoot\THIRD-PARTY-NOTICES.md","$repoRoot\lite\legal\LICENSE.webview2.txt","$repoRoot\lite\legal\NOTICE.webview2.txt" $stage -Force
$zip=Join-Path $repoRoot 'dist\Citadel-Music-Player-Lite-2.0.0-Windows-x64.zip'
Compress-Archive -Path "$stage\*" -DestinationPath $zip -Force
