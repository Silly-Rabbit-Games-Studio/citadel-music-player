param(
    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory,

    [Parameter(Mandatory = $true)]
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration
)

$pluginName = if ($Configuration -eq 'Debug') { 'qwindowsd.dll' } else { 'qwindows.dll' }
$pluginPath = Join-Path $OutputDirectory "platforms\$pluginName"

if (-not (Test-Path -LiteralPath $pluginPath -PathType Leaf)) {
    Write-Error "Missing Qt platform plugin: $pluginPath"
    exit 1
}

Write-Output "Qt platform plugin present: $pluginPath"
exit 0
