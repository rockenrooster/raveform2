# How loud play is against the song: a bot plays the same seconds three times (song alone, effects alone, both), at a stamp's size, silent on
# this PC; then tools\pleasant.py measures the sound. Lines: s = song alone, e = effects alone, x = both.
#   scripts\mix.ps1 [-Records 1,5,8] [-Phase part2] [-At 0] [-Seconds 9] [-Side A]
param([int[]]$Records = @(1, 5), [string]$Phase = 'part2', [int]$At = 0, [int]$Seconds = 9, [string]$Side = 'A', [string]$Cuts = 'random:6')
. "$PSScriptRoot\env.ps1"
$dir = Join-Path $RV_ROOT 'build\ears\mix'; New-Item -ItemType Directory -Force $dir | Out-Null
$exe = Join-Path $RV_ROOT 'build\dev\raveform2.exe'
$jobs = foreach ($r in $Records) { foreach ($v in @(@('s', '--effects 0'), @('e', '--music 0'), @('x', ''))) {
    [pscustomobject]@{ f = (Join-Path $dir ('r{0:d2}_{1}_{2}{3}' -f $r, $Phase, $Side, $v[0])); a = "--scene play --record $r --phase $Phase --at $At --side $Side --cuts $Cuts --bot steady --seed 5 --tier 0 $($v[1])" } } }
$jobs | ForEach-Object -ThrottleLimit 3 -Parallel {
    Set-Location $using:RV_ROOT
    $argv = @('--offscreen', '--fixed', '--fresh', '--film', $_.f, '--frames', "$($using:Seconds * 60)", '--res', '240x108') + @($_.a -split '\s+' | Where-Object { $_ })
    & $using:exe @argv | Select-String 'ERROR' | ForEach-Object Line
    ffmpeg -hide_banner -loglevel error -y -f f32le -ar 48000 -ac 2 -i "$($_.f).f32" -c:a pcm_s16le "$($_.f).wav"
    Remove-Item "$($_.f).video.mp4", "$($_.f).f32" -ErrorAction SilentlyContinue
}
"                             LUFS   peak  crest    low    mid  himid   high    top  rough"
$f = @($jobs | ForEach-Object { "$($_.f).wav" }); $py = Join-Path $RV_ROOT 'tools\pleasant.py'
0..2 | ForEach-Object -ThrottleLimit 3 -Parallel { $k = $_; $m = @(for ($i = $k; $i -lt $using:f.Count; $i += 3) { ($using:f)[$i] }); if ($m) { python -I -B $using:py @m | Select-Object -Skip 1 } } | Sort-Object
