# The tune is the ship's: how loud its shots stand against the band, on every song and side (rendered silently, four at a time).
# -Write: corrects src\audio\tune.inc by it; then rebuild and look again (after a change to a song, a voice or a level).
#   scripts\shots-mix.ps1 [-Write] [-Level 2] [-Songs 1,2,3] [-Seconds 9]
param([int[]]$Songs = 1..10, [int]$Level = 2, [int]$Seconds = 9, [switch]$Write)
. "$PSScriptRoot\env.ps1"
$exe = Join-Path $RV_ROOT 'build\dev\raveform2_headless.exe'
$dir = Join-Path $RV_ROOT 'build\ears\shotmix'; Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory -Force $dir | Out-Null
$jobs = foreach ($n in $Songs) { foreach ($v in @(@('A', 0), @('A', 2), @('A', 4), @('B', 0), @('B', 1), @('B', 2), @('drop', 0), @('drop', 4), @('drop', 8))) { [pscustomobject]@{ n = $n; s = $v[0]; g = $v[1] } } }
$jobs | ForEach-Object -ThrottleLimit 4 -Parallel { & $using:exe song $_.n $_.s $(if ($_.s -eq 'drop') { 4 } else { $using:Level }) $using:Seconds "$using:dir\s$('{0:d2}' -f $_.n)_$($_.s)_$($_.g).wav" shots $_.g | Out-Null }
python -I -B (Join-Path $RV_ROOT 'tools\shotmix.py') $dir @(if ($Write) { Join-Path $RV_ROOT 'src\audio\tune.inc' })
