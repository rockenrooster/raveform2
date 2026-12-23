# A film of the game with its own sound, made frame by frame (nothing is shown or heard on this PC): captures\<name>.mp4
#   scripts\film.ps1 name -A '--scene play --record 1 --phase part2 --at 30 --bot steady --seed 5' [-Seconds 10] [-Res 1920x864] [-NoBuild]
param([Parameter(Mandatory)][string]$Name, [string]$A = '', [double]$Seconds = 10, [string]$Res = '1920x864', [switch]$NoBuild, [switch]$KeepSound)  # -KeepSound: the raw samples stay as <name>.f32
. "$PSScriptRoot\env.ps1"
if (-not $NoBuild) { & "$PSScriptRoot\build.ps1" -Target raveform2 }
$dir = Join-Path $RV_ROOT 'captures'; New-Item -ItemType Directory -Force $dir | Out-Null
$f = Join-Path $dir $Name
$argv = @('--offscreen', '--fixed', '--fresh', '--film', $f, '--frames', "$([int]($Seconds * 60))", '--res', $Res) + @($A -split '\s+' | Where-Object { $_ })
Push-Location $RV_ROOT
try { & (Join-Path $RV_ROOT 'build\dev\raveform2.exe') @argv | Select-String 'ERROR|WARN|exit' | ForEach-Object Line } finally { Pop-Location }
ffmpeg -hide_banner -loglevel error -y -i "$f.video.mp4" -f f32le -ar 48000 -ac 2 -i "$f.f32" -c:v copy -c:a aac -b:a 256k -shortest "$f.mp4"
Remove-Item "$f.video.mp4" -ErrorAction SilentlyContinue
if (-not $KeepSound) { Remove-Item "$f.f32" -ErrorAction SilentlyContinue }
"$f.mp4  $([math]::Round((Get-Item "$f.mp4").Length / 1MB, 1)) MB"
