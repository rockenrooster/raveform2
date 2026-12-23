# How the bots fare on every record, in a few seconds: the clumsy one (a child: slow, sees little, never aims) and the steady one (never aims).
# The first game's bars: a child on auto-aim finishes most runs; a headliner lasts 30 to 60 seconds, the last a little longer.
#   scripts\balance.ps1 [-Seeds 24] [-Level 1] [-Skills -1,0] [-Extra '--set']
param([int]$Seeds = 24, [int]$Level = 1, [int[]]$Skills = @(-1, 0), [string]$Extra = '')
. "$PSScriptRoot\env.ps1"
$exe = Join-Path $RV_ROOT 'build\dev\raveform2_headless.exe'
$x = @($Extra -split '\s+' | Where-Object { $_ })
$jobs = foreach ($k in $Skills) { 1..10 | ForEach-Object { [pscustomobject]@{ k = $k; n = $_ } } }
$r = $jobs | ForEach-Object -ThrottleLimit 4 -Parallel {
    $l = "$(& $using:exe sim --record $_.n --seeds $using:Seeds --skill $_.k --level $using:Level @using:x 2>&1 | Select-Object -Last 1)"
    [pscustomobject]@{ k = $_.k; n = $_.n; l = $l }
}
foreach ($k in $Skills) { "bot $k   record  runs won minutes hits boss s kills  cuts  drops  flips"; $r | Where-Object k -eq $k | Sort-Object n | ForEach-Object { '{0:d2} {1}' -f $_.n, $_.l.Substring(0, [math]::Min(76, $_.l.Length)) } }
