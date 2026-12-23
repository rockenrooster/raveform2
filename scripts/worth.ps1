# No cut may be a trap: what each is worth. The steady bot plays with the crate a set brings, with one cut taken out of it or put at its third dot
# (nobody earns others); mashups with and without, their halves worn in either way. Kills a minute, seconds a headliner stands, hits taken, score: with it against without it.
#   scripts\worth.ps1 [-Records 3,6] [-Seeds 6] [-Skill 0] [-Cuts 5,7,17]   (their places in kCut, mashups from 24 on; six seeds are good to about 5 %)
param([int[]]$Records = @(3, 6), [int]$Seeds = 6, [int]$Skill = 0, [int[]]$Cuts = 0..32)
. "$PSScriptRoot\env.ps1"
$exe = Join-Path $RV_ROOT 'build\dev\raveform2_headless.exe'
$names = [regex]::Matches((Get-Content (Join-Path $RV_ROOT 'src\sim\defs.cpp') -Raw), '\n    \{"([A-Z -]+)", "[^"]+", (?:\{"|Cut::)') | ForEach-Object { $_.Groups[1].Value }
$jobs = foreach ($c in $Cuts) { foreach ($l in 0, 3) { foreach ($r in $Records) { [pscustomobject]@{ c = $c; l = $l; r = $r } } } }
$got = $jobs | ForEach-Object -ThrottleLimit 4 -Parallel {
    $a = @('--cut', $_.c, $_.l)
    $t = -split "$(& $using:exe sim --record $_.r --seeds $using:Seeds --skill $using:Skill @a | Select-Object -Last 1)"
    $n = $t | Where-Object { $_ -match '^-?[\d.]+$' } | ForEach-Object { [double]$_ }  # runs won minutes hits boss kills cuts drops flips score ...
    [pscustomobject]@{ c = $_.c; l = $_.l; r = $_.r; won = $n[1]; kpm = $n[5] / $n[2]; hits = $n[3]; boss = $n[4]; score = $n[9] }
}
'{0,-15} {1,8} {2,10} {3,8} {4,8}' -f '', 'kills', 'headliner', 'hits', 'score'
foreach ($c in $Cuts) {
    $w = @($got | Where-Object { $_.c -eq $c -and $_.l -eq 3 }); $o = @($got | Where-Object { $_.c -eq $c -and $_.l -eq 0 })
    $q = { param($k) $x = 0.0; foreach ($r in $Records) { $x += [math]::Log([math]::Max(0.05, ($w | Where-Object r -eq $r).$k) / [math]::Max(0.05, ($o | Where-Object r -eq $r).$k)) }; 100 * ([math]::Exp($x / $Records.Count) - 1) }
    '{0,-15} {1,7:+0;-0}% {2,9:+0;-0}% {3,8:n1} {4,7:+0;-0}%' -f $names[$c], (& $q 'kpm'), (& $q 'boss'), (($w | Measure-Object hits -Average).Average - ($o | Measure-Object hits -Average).Average), (& $q 'score')
}
