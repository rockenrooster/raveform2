# Which effects make the noise in a scene: a bot plays it silently off screen; each effect's number, summed power (its own loudness times how loud and
# how often it was asked for) against all of them.   scripts\loud.ps1 -Record 1 [-Phase part2] [-At 24] [-Seconds 8] [-Cuts 'random:7']
param([int]$Record = 1, [string]$Phase = 'part2', [int]$At = 24, [int]$Seconds = 8, [string]$Cuts = 'random:7', [string]$Side = 'A')
. "$PSScriptRoot\env.ps1"
$exe = Join-Path $RV_ROOT 'build\dev\raveform2.exe'; $f = Join-Path $RV_ROOT "build\ears\loud$Record"
$env:RV_SFX = '1'
Push-Location $RV_ROOT
$log = & $exe --offscreen --fixed --fresh --film $f --frames ($Seconds * 60) --res 240x108 --scene play --record $Record --phase $Phase --at $At --side $Side --cuts $Cuts --bot steady --seed 5 --tier 0 --music 0
Pop-Location; Remove-Item Env:RV_SFX; Remove-Item "$f.video.mp4", "$f.f32" -ErrorAction SilentlyContinue
$names = ([regex]::Match((Get-Content (Join-Path $RV_ROOT 'src\audio\shots.h') -Raw), 'enum Shot : u8 \{([^}]*)kShots').Groups[1].Value -replace '\s', '') -split ','
$dir = Join-Path $RV_ROOT 'build\ears\shots'
if (-not (Test-Path (Join-Path $dir '*.wav'))) { New-Item -ItemType Directory -Force $dir | Out-Null; & (Join-Path $RV_ROOT 'build\dev\raveform2_headless.exe') shots each $dir | Out-Null }
$log | Select-String '^SFX' | ForEach-Object { $p = $_.Line -split ' '; [pscustomobject]@{ id = [int]$p[2]; g = [double]$p[3]; what = ($p[5..6] -join ' ') } } | Group-Object id | ForEach-Object {
    [pscustomobject]@{ name = $names[[int]$_.Name]; times = $_.Count; power = [math]::Sqrt(($_.Group | ForEach-Object { $_.g * $_.g } | Measure-Object -Sum).Sum); by = (($_.Group | Group-Object what | Sort-Object Count -Descending | Select-Object -First 3 | ForEach-Object { "$($_.Name) x$($_.Count)" }) -join ', ') }
} | Sort-Object power -Descending | Select-Object -First 14 | ForEach-Object { '{0,-10} {1,4} times, {2,5:n2} together   {3}' -f $_.name, $_.times, $_.power, $_.by }
