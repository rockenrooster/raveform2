# After any change to a song, a voice or a level: everything measured into place again and built. Every part to its role's loudness and every pitch of
# the ship's instruments to one strike (levels.ps1), then the tune in front of the band (shots-mix.ps1). A minute and a half: run it in the background.
#   scripts\tune-up.ps1
. "$PSScriptRoot\env.ps1"
$build = { param($t) & "$PSScriptRoot\build.ps1" -Target $t 2>&1 | Select-String 'error|FAILED|ok:' | Select-Object -First 20 | ForEach-Object Line }
& $build 'raveform2_headless'
& "$PSScriptRoot\levels.ps1"
& $build 'raveform2_headless'
& "$PSScriptRoot\shots-mix.ps1" -Write -Seconds 7 | Select-Object -Last 1
& $build 'raveform2_headless,raveform2'
& "$PSScriptRoot\shots-mix.ps1" -Seconds 7
