# What stands in for ears: every song (side A, side B, the drop) against the first game's ten approved tracks. About fifteen seconds.
# As in play: the ship fires -Shots a beat (its shots are the tune), the kick drum is quiet; -Band 2: with the player's whole band at that level;
# -Shots -1: the song as the menus play it.      scripts\ears.ps1 [-Songs 2,4] [-Level 3] [-Shots 4] [-Band 0]
param([int[]]$Songs = 1..10, [int]$Level = 3, [int]$Seconds = 12, [int]$Shots = 4, [int]$Band = 0)
. "$PSScriptRoot\env.ps1"
$dir = Join-Path $RV_ROOT 'build\ears'; New-Item -ItemType Directory -Force $dir | Out-Null
$exe = Join-Path $RV_ROOT 'build\dev\raveform2_headless.exe'
$jobs = foreach ($n in $Songs) { foreach ($v in @(@('A', $Level), @('B', $Level), @('drop', 4))) { [pscustomobject]@{ n = $n; s = $v[0]; l = $v[1]; f = (Join-Path $dir ('s{0:d2}_{1}.wav' -f $n, $v[0])) } } }
$jobs | ForEach-Object -ThrottleLimit 4 -Parallel {
    $x = @(if ($using:Band) { 'band', $using:Band } elseif ($using:Shots -ge 0) { 'shots', $(if ($_.s -eq 'B') { [int][math]::Ceiling($using:Shots / 2) } else { $using:Shots }) })
    & $using:exe song $_.n $_.s $_.l $using:Seconds $_.f @x | Out-Null
}
$f = @($jobs | ForEach-Object { $_.f }); $py = Join-Path $RV_ROOT 'tools\pleasant.py'
"                             LUFS   peak  crest    low    mid  himid   high    top  rough"
0..3 | ForEach-Object -ThrottleLimit 4 -Parallel { $k = $_; $m = @(for ($i = $k; $i -lt $using:f.Count; $i += 4) { ($using:f)[$i] }); if ($m) { python -I -B $using:py @m | Select-Object -Skip 1 } } | Sort-Object
