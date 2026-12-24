# Who sings? A bot plays (silently, at a stamp's size) while every kind of sound goes into its own file; then tools\who_sings.py asks for every bullet:
# is its note a full note of the tune, and does it stand in front of everything else that sounds just then? The first game's figures are in the tool.
#   scripts\who-sings.ps1 [-Records 1,4,8] [-Phase part2] [-At 0] [-Side A] [-Seconds 14] [-Bot steady] [-Cuts random:4] [-Keep]
param([int[]]$Records = @(1, 4, 8), [string]$Phase = 'part2', [int]$At = 0, [string]$Side = 'A', [int]$Seconds = 14, [string]$Bot = 'steady', [string]$Cuts = 'random:4', [string]$More = '', [switch]$Keep)
. "$PSScriptRoot\env.ps1"
$dir = Join-Path $RV_ROOT 'build\ears\who'; New-Item -ItemType Directory -Force $dir | Out-Null
$exe = Join-Path $RV_ROOT 'build\dev\raveform2.exe'
$jobs = foreach ($r in $Records) { $n = 'r{0:d2}_{1}_{2}' -f $r, $Phase, $Side; [pscustomobject]@{ f = (Join-Path $dir $n); a = "--offscreen --fixed --fresh --film `"$dir\$n`" --frames $($Seconds * 60) --res 240x108 --tier 0 --scene play --record $r --phase $Phase --at $At --side $Side $(if ($Cuts) { "--cuts $Cuts" }) --bot $Bot --seed 5 $More" } }
$jobs | ForEach-Object -ThrottleLimit 3 -Parallel {
    $i = [Diagnostics.ProcessStartInfo]::new($using:exe, $_.a); $i.WorkingDirectory = $using:RV_ROOT; $i.UseShellExecute = $false; $i.CreateNoWindow = $true; $i.RedirectStandardOutput = $true
    $i.Environment['RV_STEMS'] = "$($_.f).stems"
    $p = [Diagnostics.Process]::Start($i); $p.StandardOutput.ReadToEnd() -split "`n" | Select-String 'ERROR' | ForEach-Object Line; $p.WaitForExit()
    Remove-Item "$($_.f).video.mp4", "$($_.f).f32" -ErrorAction SilentlyContinue
}
python -I -B (Join-Path $RV_ROOT 'tools\who_sings.py') @($jobs | ForEach-Object { "$($_.f).stems" })
if (-not $Keep) { $jobs | ForEach-Object { Remove-Item "$($_.f).stems", "$($_.f).stems.txt", "$($_.f).stems.shots" -ErrorAction SilentlyContinue } }
