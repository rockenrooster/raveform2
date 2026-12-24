# Can you tell the enemies from the floor, the effects and your own bullets? Pictures of a bot's real play on every record and side, the colours
# measured where the game says that something stands (tools\who_is_who.py). A minute and a half; -Pictures also lays them side by side.
#   scripts\who-is-who.ps1 [-Records 1,5,9] [-Name now] [-Pictures] [-A '--tier 2']
param([int[]]$Records = 1..10, [string]$Name = 'now', [switch]$Pictures, [string]$A = '', [string]$Exe = 'build\dev\raveform2.exe')
. "$PSScriptRoot\env.ps1"
$dir = Join-Path $RV_ROOT "build\who\$Name"
[System.Diagnostics.Process]::GetCurrentProcess().PriorityClass = 'BelowNormal'  # (somebody may be playing on this PC)
& python -I -B (Join-Path $RV_ROOT 'tools\who_is_who.py') (Join-Path $RV_ROOT $Exe) $dir ($Records -join ',') @($A -split '\s+' | Where-Object { $_ })
if ($Pictures) {
    foreach ($s in 'A', 'B') {
        $sheet = "captures/who_${Name}_$s.jpg"
        Push-Location $RV_ROOT
        try { & bash tools/sheet.sh $sheet 2 960 @($Records | ForEach-Object { "build/who/$Name/$_$s.png" }) } finally { Pop-Location }
        $sheet
    }
}
