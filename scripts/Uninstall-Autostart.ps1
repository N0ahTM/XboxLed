<#
.SYNOPSIS
    Stops xboxled.exe, removes it from autostart and deletes the installed copy.
#>
$ErrorActionPreference = 'Stop'

$installDirectory = Join-Path $env:LOCALAPPDATA 'Programs\XboxLed'
$autostartKey     = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'

Get-Process -Name xboxled -ErrorAction Ignore | Stop-Process
Wait-Process -Name xboxled -Timeout 5 -ErrorAction Ignore

Remove-ItemProperty -Path $autostartKey -Name 'XboxLed' -ErrorAction Ignore
Remove-Item $installDirectory -Recurse -Force -ErrorAction Ignore

Write-Host 'XboxLed was removed. The LED turns on again the next time a controller connects.'
