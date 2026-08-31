param(
    [Parameter(Mandatory = $true)][string]$AppPath,
    [Parameter(Mandatory = $true)][string]$AppleId,
    [Parameter(Mandatory = $true)][string]$TeamId
)

Write-Output "Notarization requires a signed app, an app-specific password, and an approved Apple account."
Write-Output "Package: $AppPath"
Write-Output "Apple ID: $AppleId"
Write-Output "Team ID: $TeamId"
exit 2
