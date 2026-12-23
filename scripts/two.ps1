# Two copies of the game on this PC, without windows or sound, playing B2B over the loopback network with bots.
#   scripts\two.ps1 [-Record 1] [-Seconds 60] [-NoBuild] [-Shot]
param([int]$Record = 1, [int]$Seconds = 60, [switch]$NoBuild, [string]$Bot = 'steady', [string]$Extra = '')
. "$PSScriptRoot\env.ps1"
if (-not $NoBuild) { & "$PSScriptRoot\build.ps1" -Target raveform2 }
$dir = Join-Path $RV_ROOT 'build\two'; New-Item -ItemType Directory -Force $dir | Out-Null
Copy-Item (Join-Path $RV_ROOT 'build\dev\raveform2.exe') (Join-Path $dir 'rf2.exe') -Force
$common = "--offscreen --silent --fresh --flow --bot $Bot --res 960x432 --tier 0 --record $Record --seconds $Seconds $Extra"
$p = foreach ($r in 'host', 'join:127.0.0.1') {
    $n = $r.Substring(0, 4)
    Start-Process -FilePath (Join-Path $dir 'rf2.exe') -ArgumentList "$common --net $r --seed $(if ($n -eq 'host') { 5 } else { 9 })" -WorkingDirectory $dir -WindowStyle Hidden -PassThru `
        -RedirectStandardOutput (Join-Path $dir "$n.log") -RedirectStandardError (Join-Path $dir "$n.err")
    Start-Sleep -Milliseconds 1500
}
$p | ForEach-Object { if (-not $_.WaitForExit(($Seconds + 60) * 1000)) { Stop-Process -Id $_.Id -Force; "stopped $($_.Id) by force" } }
foreach ($n in 'host', 'join') { "== $n"; Get-Content (Join-Path $dir "$n.log"), (Join-Path $dir "$n.err") | Select-String 'net:|flow|ERROR|WARN|RVBENCH|exit' | Select-Object -Last 22 | ForEach-Object { $_.Line.Substring(0, [math]::Min(210, $_.Line.Length)) } }
