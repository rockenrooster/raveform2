# The tune is the ship's: how far every shot's note stands in front of the band at its own moment (tools\who_sings.py has the measure and the first
# game's figures), for every song: side A, side B, the drop. Half a minute, silent, four at a time.
# -Write: corrects src\audio\tune.inc by it; then rebuild (after a change to a song, a voice or a level).
#   scripts\shots-mix.ps1 [-Write] [-Level 2] [-Songs 1,2,3] [-Seconds 9] [-Thumb]
param([int[]]$Songs = 1..10, [int]$Level = 2, [int]$Seconds = 9, [switch]$Write, [switch]$Thumb, [switch]$Keep)
. "$PSScriptRoot\env.ps1"
$exe = Join-Path $RV_ROOT 'build\dev\raveform2_headless.exe'
$dir = Join-Path $RV_ROOT 'build\ears\shotmix'; Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory -Force $dir | Out-Null
$k = $(if ($Thumb) { 2 } else { 1 })
$jobs = foreach ($n in $Songs) { foreach ($v in @(@('A', $Level, 2), @('B', $Level, 2), @('drop', 4, 4))) { [pscustomobject]@{ f = (Join-Path $dir ('s{0:d2}_{1}' -f $n, $v[0])); a = "song $n $($v[0]) $($v[1]) $Seconds" ; g = $v[2] * $k } } }
$jobs | ForEach-Object -ThrottleLimit 4 -Parallel {
    $i = [Diagnostics.ProcessStartInfo]::new($using:exe, "$($_.a) `"$($_.f).wav`" shots $($_.g)"); $i.UseShellExecute = $false; $i.CreateNoWindow = $true; $i.RedirectStandardOutput = $true; $i.Environment['RV_STEMS'] = "$($_.f).stems"
    $p = [Diagnostics.Process]::Start($i); $null = $p.StandardOutput.ReadToEnd(); $p.WaitForExit()
}
python -I -B (Join-Path $RV_ROOT 'tools\shotmix.py') $dir @(if ($Write) { Join-Path $RV_ROOT 'src\audio\tune.inc' })
if (-not $Keep) { Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue }
