# After a change to a song or a voice: measures every part of every song alone and writes src\audio\trims.inc, which brings each to its
# role's loudness. Then rebuild. (Four songs at a time; about a minute.)   scripts\levels.ps1
. "$PSScriptRoot\env.ps1"
$exe = Join-Path $RV_ROOT 'build\dev\raveform2_headless.exe'
$rows = 1..10 | ForEach-Object -ThrottleLimit 4 -Parallel { [pscustomobject]@{ n = $_; row = (& $using:exe levels $_ | Where-Object { $_ -match '^\s*\{' }) } } | Sort-Object n
if (@($rows | Where-Object { $_.row }).Count -ne 10) { throw 'a song could not be measured' }
$text = "// Written by scripts/levels.ps1: what brings each part to its role's loudness (decibels).`ninline float partTrim(int song, int part) {`n    static const float k[11][48] = {`n        {},`n" +
    (($rows | ForEach-Object { $_.row.TrimEnd() }) -join "`n") + "`n    };`n    return k[song][part];`n}`n"
[IO.File]::WriteAllText((Join-Path $RV_ROOT 'src\audio\trims.inc'), $text)
'[levels] written; now rebuild'
