# After a change to a song or a voice: measures every part of every song alone and writes src\audio\trims.inc, which brings each to its
# role's loudness; and every pitch of the ship's instruments, so that each note of the tune strikes equally loud (src\audio\even.inc). Then rebuild,
# and scripts\shots-mix.ps1 -Write. (Four songs at a time; half a minute.)   scripts\levels.ps1
. "$PSScriptRoot\env.ps1"
$exe = Join-Path $RV_ROOT 'build\dev\raveform2_headless.exe'
$rows = 1..10 | ForEach-Object -ThrottleLimit 4 -Parallel { [pscustomobject]@{ n = $_; row = (& $using:exe levels $_ | Where-Object { $_ -match '^\s*\{' }) } } | Sort-Object n
if (@($rows | Where-Object { $_.row }).Count -ne 10) { throw 'a song could not be measured' }
if ($bad = @($rows | Where-Object { $_.row -match '[{ ]-?30\.0f' })) { throw "song $($bad.n -join ', '): a part is more than 30 dB from its place: silent, or it runs wild" }
$text = "// Written by scripts/levels.ps1: what brings each part to its role's loudness (decibels).`ninline float partTrim(int song, int part) {`n    static const float k[11][48] = {`n        {},`n" +
    (($rows | ForEach-Object { $_.row.TrimEnd() }) -join "`n") + "`n    };`n    return k[song][part];`n}`n"
[IO.File]::WriteAllText((Join-Path $RV_ROOT 'src\audio\trims.inc'), $text)
$rows = 1..10 | ForEach-Object -ThrottleLimit 4 -Parallel { [pscustomobject]@{ n = $_; row = (& $using:exe even $_ | Where-Object { $_ -match '^\s*\{' }) } } | Sort-Object n
if (@($rows | Where-Object { $_.row }).Count -ne 10) { throw 'an instrument could not be measured' }
$f = Join-Path $RV_ROOT 'src\audio\even.inc'; $t = [IO.File]::ReadAllText($f)
$t = [regex]::Replace($t, '(?s)\[kEvenN\] = \{.*?\};', "[kEvenN] = {`n        {},`n" + (($rows | ForEach-Object { $_.row.TrimEnd() }) -join "`n") + "`n    };")
[IO.File]::WriteAllText($f, $t)
'[levels] written; now rebuild'
