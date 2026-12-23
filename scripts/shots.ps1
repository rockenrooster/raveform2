# Several pictures at once.  scripts\shots.ps1 title,crate,drop   (names below; all of them without an argument)
param([string[]]$Names = @(), [switch]$NoBuild, [int]$Record = 1, [string]$Extra = '', [string]$Prefix = '')
. "$PSScriptRoot\env.ps1"
if (-not $NoBuild) { & "$PSScriptRoot\build.ps1" -Target raveform2 }
$p = "--scene play --fresh --record $Record --bot steady --seed 5"
$all = [ordered]@{
    title    = @('--scene game --fresh --seed 5', 260)
    crate    = @('--scene game --fresh --seed 5 --screen crate', 200)
    settings = @('--scene game --fresh --seed 5 --screen settings', 100)
    start    = @("$p", 200)
    part1    = @("$p --at 60", 60)
    pick     = @("$p --phase pick1", 70)
    part2    = @("$p --phase part2 --at 40", 60)
    drop     = @("$p --phase drop --at 3", 40)
    bossin   = @("$p --phase bossin --at 2", 60)
    boss     = @("$p --phase boss --at 12", 60)
    runout   = @("$p --phase runout --at 1", 60)
    pause    = @("$p --cuts random:9 --at 90 --screen pause", 60)
    result   = @("$p --phase runout --at 4 --screen result", 130)
    over     = @("$p --at 90 --screen over", 90)
}
foreach ($n in $(if ($Names.Count) { $Names } else { $all.Keys })) {
    $s = $all[$n]
    if (-not $s) { Write-Host "no picture named $n"; continue }
    $o = & "$PSScriptRoot\shot.ps1" "$Prefix$n" -NoBuild -A "$($s[0]) $Extra" -Frames $s[1] 2>&1
    "$Prefix${n}: $($o | Select-Object -Last 1)"
}
