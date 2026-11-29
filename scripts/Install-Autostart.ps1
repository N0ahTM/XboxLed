<#
.SYNOPSIS
    Installs xboxled.exe for the current user and starts it at every sign-in.
.DESCRIPTION
    Copies the release build to %LOCALAPPDATA%\Programs\XboxLed, so that later
    rebuilds are not blocked by the running program, registers it under the
    current user's "Run" registry key and starts it. Needs no administrator rights.
.PARAMETER Brightness
    Brightness of the Xbox button LED: 0 switches it off, 50 is the maximum.
#>
param(
    [ValidateRange(0, 50)]
    [int] $Brightness = 0
)

$ErrorActionPreference = 'Stop'

$builtExecutable     = Join-Path $PSScriptRoot '..\build\x64\Release\xboxled.exe'
$installDirectory    = Join-Path $env:LOCALAPPDATA 'Programs\XboxLed'
$installedExecutable = Join-Path $installDirectory 'xboxled.exe'
$autostartKey        = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'

if (-not (Test-Path $builtExecutable)) {
    throw "Build the project first: cmake --preset windows-x64; cmake --build --preset release-x64"
}

Get-Process -Name xboxled -ErrorAction Ignore | Stop-Process
Wait-Process -Name xboxled -Timeout 5 -ErrorAction Ignore

New-Item -ItemType Directory -Path $installDirectory -Force | Out-Null
Copy-Item $builtExecutable $installedExecutable -Force

Set-ItemProperty -Path $autostartKey -Name 'XboxLed' -Value "`"$installedExecutable`" $Brightness"
Start-Process -FilePath $installedExecutable -ArgumentList $Brightness

Write-Host "Installed to $installedExecutable (brightness $Brightness) and registered for autostart."
