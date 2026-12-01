param([string]$DllPath = '', [string]$ResultName = 'inject-result.txt', [string]$LoaderPath = '')
$ErrorActionPreference = 'Stop'
$binaryDirectory = Join-Path $PSScriptRoot 'bin'
$dll = if ($DllPath) { $DllPath } else { Join-Path $binaryDirectory 'hdplayer-esp-current.dll' }
$injector = if ($LoaderPath) { $LoaderPath } else { Join-Path $binaryDirectory 'hdplayer-inject.exe' }
if (-not (Test-Path -LiteralPath $dll) -or -not (Test-Path -LiteralPath $injector)) {
    throw 'Build the DLL and injector with build.cmd first.'
}
$resultPath = Join-Path $binaryDirectory $ResultName
'Starting Windows DLL loader' | Set-Content -LiteralPath $resultPath -Encoding utf8
try {
    $launchInfo = New-Object Diagnostics.ProcessStartInfo
    $launchInfo.FileName = $injector
    $launchInfo.Arguments = '"' + $dll + '"'
    $launchInfo.UseShellExecute = $false
    $launchInfo.CreateNoWindow = $true
    $launchInfo.RedirectStandardOutput = $true
    $launchInfo.RedirectStandardError = $true
    $loaderProcess = New-Object Diagnostics.Process
    $loaderProcess.StartInfo = $launchInfo
    [void]$loaderProcess.Start()
    $outputTask = $loaderProcess.StandardOutput.ReadToEndAsync()
    $errorTask = $loaderProcess.StandardError.ReadToEndAsync()
    if (-not $loaderProcess.WaitForExit(30000)) { throw 'Windows DLL loader did not finish within 30 seconds.' }
    Add-Content -LiteralPath $resultPath -Value $outputTask.Result
    Add-Content -LiteralPath $resultPath -Value $errorTask.Result
    $injectExit = $loaderProcess.ExitCode
    Add-Content -LiteralPath $resultPath -Value "ExitCode=$injectExit"
    $loaderProcess.Dispose()
    exit $injectExit
} catch {
    Add-Content -LiteralPath $resultPath -Value $_.Exception.ToString()
    exit 1
}
