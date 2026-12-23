# What Android itself shows over the game (its installer, the permission for it): lists the words on the screen, or taps one of them.
# Only while this project holds the phone's lock (scripts\hands.ps1 -Hold), and only in this game, the installer and the settings.
#   scripts\phone-ui.ps1 [-Tap 'Update'] [-Shot name]
param([string]$Serial = 'moto', [string]$Tap = '', [string]$Shot = '')
. "$PSScriptRoot\env.ps1"
$s = Resolve-RvSerial $Serial
$lock = Join-Path $RV_LOCKS "$(Get-RvDeviceId $s).lock"
if ($s -notmatch '^emulator-5570$') {  # (our own emulator needs no lock)
    if (-not (Test-Path $lock) -or (Get-Content $lock -Raw) -notmatch '^raveform2\b') { throw "the phone's lock is not ours" }
    Set-Content -Path $lock -Value "raveform2 $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
}
$ours = "^($([regex]::Escape($RV_APP_ID))|com\.(google\.)?android\.packageinstaller|com\.android\.settings|com\.android\.permissioncontroller)$"
$x = (& $RV_ADB -s $s exec-out 'uiautomator dump /data/local/tmp/rf2_ui.xml > /dev/null 2>&1; cat /data/local/tmp/rf2_ui.xml; rm -f /data/local/tmp/rf2_ui.xml') -join ''
$nodes = @()
if ($x -match '<hierarchy') { $nodes = @(([xml]$x.Substring($x.IndexOf('<?xml'))).SelectNodes('//node') | Where-Object { $_.text -or $_.'content-desc' -or $_.checkable -eq 'true' }) }
"in front: $(Get-RvForegroundPackage $s)"
if ($Tap) {
    $n = $nodes | Where-Object { ($_.text -eq $Tap -or $_.'content-desc' -eq $Tap) -and $_.package -match $ours } | Select-Object -First 1
    if (-not $n) { "no '$Tap' here" } elseif ($n.bounds -match '\[(\d+),(\d+)\]\[(\d+),(\d+)\]') {
        $cx = ([int]$Matches[1] + [int]$Matches[3]) / 2; $cy = ([int]$Matches[2] + [int]$Matches[4]) / 2
        & $RV_ADB -s $s shell input tap ([int]$cx) ([int]$cy)
        "tapped '$Tap' at $([int]$cx) $([int]$cy)"
    }
} else { $nodes | Select-Object -First 30 | ForEach-Object { "{0} | {1}{2} | {3} {4}" -f ($_.package -replace '^.*\.', ''), $_.text, $(if ($_.'content-desc') { " ($($_.'content-desc'))" }), $_.bounds, $(if ($_.checkable -eq 'true') { "checked=$($_.checked)" }) } }
if ($Shot) {
    $png = Join-Path $RV_ROOT "captures\$Shot.png"
    cmd /c "`"$RV_ADB`" -s `"$s`" exec-out screencap -p > `"$png`""
    ffmpeg -hide_banner -loglevel error -y -i $png -vf 'scale=1200:1200:force_original_aspect_ratio=decrease:flags=lanczos' -q:v 3 ($png -replace '\.png$', '.jpg'); Remove-Item $png
}
