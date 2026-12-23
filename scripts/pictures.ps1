# The readme's pictures, all at once: captures\rm_*.jpg and a sheet of them (captures\rm_sheet.jpg). Look at the sheet, then -Install.
#   scripts\pictures.ps1 [-Names start,b] [-Install]
param([string[]]$Names = @(), [switch]$Install)
. "$PSScriptRoot\env.ps1"
$p = '--scene play --fresh --taught --bot steady --tier 3'
$all = [ordered]@{
    title = @('--scene game --fresh --seed 5 --tier 3', 260)
    start = @("$p --record 1 --seed 5 --no-hud", 200)
    drop  = @("$p --record 1 --seed 5 --phase part2 --at 30 --cuts harmony:2,splash:1,hype --no-hud", 430)
    b     = @("$p --record 1 --side B --seed 8 --phase part1 --at 40 --no-hud", 40)
    mash  = @("$p --record 7 --side B --seed 5 --phase part1 --at 26 --no-hud", 40)
    boss  = @("$p --record 1 --seed 5 --phase boss --at 12", 60)
    choir = @("$p --record 9 --seed 14 --phase bossdead --at 4.6 --no-hud", 170)
    cuts  = @("$p --record 2 --seed 5 --phase part2 --at 10 --cuts hi-hats:2,laser:2,quills:2,blot:1,sidechain:2,feedback:2,harmony:2", 40)
    '5'   = @("$p --record 5 --seed 11 --phase part2 --at 44 --cuts random:10", 60)
}
$do = @($(if ($Names.Count) { $Names } else { $all.Keys }) | ForEach-Object { [pscustomobject]@{ n = "$_"; a = $all["$_"][0]; f = $all["$_"][1] } })
$dir = Join-Path $RV_ROOT 'captures'
if (-not $Install) {
    $do | ForEach-Object -ThrottleLimit 3 -Parallel { & "$using:PSScriptRoot\shot.ps1" "rm_$($_.n)" -NoBuild -Width 1600 -A $_.a -Frames $_.f | Select-String 'ERROR' }
    $sheet = @($do | ForEach-Object { "captures/rm_$($_.n).jpg" })
    Push-Location $RV_ROOT; try { bash tools/sheet.sh captures/rm_sheet.jpg 2 1000 @sheet } finally { Pop-Location }
    return
}
foreach ($x in $do) { if (Test-Path "$dir\rm_$($x.n).jpg") { Move-Item "$dir\rm_$($x.n).jpg" (Join-Path $RV_ROOT "docs\pictures\$($x.n).jpg") -Force } }
Remove-Item "$dir\rm_*.jpg" -ErrorAction SilentlyContinue
Get-ChildItem (Join-Path $RV_ROOT 'docs\pictures') | ForEach-Object { "$($_.Name) $([int]($_.Length / 1KB)) KB" }
