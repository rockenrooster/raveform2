# What both players see at about the same moment: captures\two_host.jpg, two_join.jpg.   scripts\two-shot.ps1 [-Record 1] [-Frames 2600]
param([int]$Record = 1, [int]$Frames = 2600, [string]$Extra = '', [string]$Bot = 'steady')
. "$PSScriptRoot\env.ps1"
$dir = Join-Path $RV_ROOT 'build\two'; New-Item -ItemType Directory -Force $dir | Out-Null
Copy-Item (Join-Path $RV_ROOT 'build\dev\raveform2.exe') (Join-Path $dir 'rf2.exe') -Force
$cap = Join-Path $RV_ROOT 'captures'
$p = foreach ($r in 'host', 'join:127.0.0.1') {
    $n = $r.Substring(0, 4)
    Start-Process -FilePath (Join-Path $dir 'rf2.exe') -ArgumentList "--offscreen --silent --fresh --bot $Bot --res 1800x810 --tier 2 --record $Record --net $r --seed $(if ($n -eq 'host') { 5 } else { 9 }) --shot `"$cap\two_$n.png`" --frames $Frames $Extra" `
        -WorkingDirectory $dir -WindowStyle Hidden -PassThru -RedirectStandardOutput (Join-Path $dir "$n.log") -RedirectStandardError (Join-Path $dir "$n.err")
    Start-Sleep -Milliseconds 1500
}
$p | ForEach-Object { if (-not $_.WaitForExit(150000)) { Stop-Process -Id $_.Id -Force; "stopped $($_.Id)" } }
foreach ($n in 'host', 'join') { if (Test-Path "$cap\two_$n.png") { ffmpeg -hide_banner -loglevel error -y -i "$cap\two_$n.png" -vf 'scale=1200:-2:flags=lanczos' -q:v 3 "$cap\two_$n.jpg"; Remove-Item "$cap\two_$n.png" } else { "no picture from $n"; Get-Content (Join-Path $dir "$n.err") -Tail 4 } }
