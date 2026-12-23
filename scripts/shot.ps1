# Pictures from the desktop build, without a window: a JPEG copy small enough to look at.
#   scripts\shot.ps1 name [-A '--scene look --side B'] [-Frames 200] [-Res 2400x1080] [-Width 1500] [-Strip n] [-NoBuild] [-Debug]
param([Parameter(Mandatory)][string]$Name, [string]$A = '', [int]$Frames = 200, [string]$Res = '2400x1080', [int]$Width = 1500, [int]$Strip = 1,
      [int]$Step = 6, [switch]$NoBuild, [switch]$Validate)
. "$PSScriptRoot\env.ps1"
if (-not $NoBuild) { & "$PSScriptRoot\build.ps1" -Target raveform2 }
$dir = Join-Path $RV_ROOT 'captures'; New-Item -ItemType Directory -Force $dir | Out-Null
$png = Join-Path $dir "$Name.png"
$argv = @('--offscreen', '--silent', '--shot', $png, '--frames', "$Frames", '--res', $Res) + @($A -split '\s+' | Where-Object { $_ })
if ($Strip -gt 1) { $argv += @('--strip', "$Strip", '--strip-step', "$Step") }
if ($Validate) { $argv += '--validate' }
Push-Location $RV_ROOT
try { & (Join-Path $RV_ROOT 'build\dev\raveform2.exe') @argv; "exit $LASTEXITCODE" } finally { Pop-Location }
Get-ChildItem $dir -Filter "$Name*.png" | Where-Object { $_.BaseName -match "^$([regex]::Escape($Name))(_?\d+)?$" } | ForEach-Object {  # (not another picture whose name begins the same)
    ffmpeg -hide_banner -loglevel error -y -i $_.FullName -vf "scale=${Width}:-2:flags=lanczos" -q:v 3 ($_.FullName -replace '\.png$', '.jpg')
    Remove-Item $_.FullName
}
