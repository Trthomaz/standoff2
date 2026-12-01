$ErrorActionPreference = 'Stop'
$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = New-Object Security.Principal.WindowsPrincipal($identity)
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    $arguments = '-NoProfile -ExecutionPolicy Bypass -File "' + $PSCommandPath + '"'
    $process = Start-Process powershell.exe -Verb RunAs -ArgumentList $arguments -Wait -PassThru
    exit $process.ExitCode
}
& (Join-Path $PSScriptRoot 'run.ps1') `
    -DllPath (Join-Path $PSScriptRoot 'bin\hdplayer-esp-current.dll') `
    -LoaderPath (Join-Path $PSScriptRoot 'bin\hdplayer-inject.exe') `
    -ResultName 'inject-result.txt'
