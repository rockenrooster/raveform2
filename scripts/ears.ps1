# What stands in for ears: every song (side A, side B, the drop) against the first game's ten approved tracks. About fifteen seconds.
#   scripts\ears.ps1 [-Songs 2,4] [-Level 3]
param([int[]]$Songs = 1..10, [int]$Level = 3, [int]$Seconds = 16)
. "$PSScriptRoot\env.ps1"
$dir = Join-Path $RV_ROOT 'build\ears'; New-Item -ItemType Directory -Force $dir | Out-Null
$exe = Join-Path $RV_ROOT 'build\dev\raveform2_headless.exe'
$jobs = foreach ($n in $Songs) { foreach ($v in @(@('A', $Level), @('B', $Level), @('drop', 4))) { [pscustomobject]@{ n = $n; s = $v[0]; l = $v[1]; f = (Join-Path $dir ('s{0:d2}_{1}.wav' -f $n, $v[0])) } } }
$jobs | ForEach-Object -ThrottleLimit 4 -Parallel { & $using:exe song $_.n $_.s $_.l $using:Seconds $_.f | Out-Null }
$f = @($jobs | ForEach-Object { $_.f }); $py = Join-Path $RV_ROOT 'tools\pleasant.py'
"                             LUFS   peak  crest    low    mid  himid   high    top  rough"
0..3 | ForEach-Object -ThrottleLimit 4 -Parallel { $k = $_; $m = @(for ($i = $k; $i -lt $using:f.Count; $i += 4) { ($using:f)[$i] }); if ($m) { python -I -B $using:py @m | Select-Object -Skip 1 } } | Sort-Object
