# Real touches on a shared phone, played by the phone itself from one script (so the timing does not depend on the Wi-Fi).
# It takes the phone's lock and touches nothing unless this game is in front.
#   scripts\hands.ps1 [-Install] [-Clear] [-Start] [-A '...'] [-Do 'tap 1200 900; wait 2; shot a; swipe 300 800 600 800 900; key BACK; home; front; log'] [-Hold]
# -Hold keeps the lock (30 minutes at most) for the next call; the last call goes without it, and stops the game.
param([string]$Serial = 'moto', [switch]$Install, [switch]$Clear, [switch]$Start, [string]$A = '', [string]$Do = '', [switch]$Hold, [string]$Apk = 'build\apk\game.apk',
      [int]$LockWait = 600, [int]$Lines = 25)
. "$PSScriptRoot\env.ps1"
$s = Resolve-RvSerial $Serial
Assert-RvDevice $s
$lock = Enter-RvDeviceLock $s -WaitSeconds $LockWait
try {
    if ($Install) { & $RV_ADB -s $s install -r -t (Join-Path $RV_ROOT $Apk) | Select-Object -Last 1 }
    if ($Clear) { & $RV_ADB -s $s shell pm clear $RV_APP_ID }
    if ($Start) { "started, pid $(Start-RvApp $s $A)" }
    $sh = @("P=$RV_APP_ID", 'ok() { dumpsys activity activities | grep -E "mResumedActivity|topResumedActivity" | head -1 | grep -q "$P/"; }')
    $shots = @()
    $log = $false
    foreach ($c in ($Do -split ';')) {
        $w = @($c.Trim() -split '\s+')
        switch ($w[0]) {
            '' { }
            'wait' { $sh += "sleep $($w[1])" }
            'tap' { $sh += "ok && input tap $($w[1]) $($w[2]) || echo 'not in front: $c'" }
            'swipe' { $sh += "ok && input swipe $($w[1]) $($w[2]) $($w[3]) $($w[4]) $($w[5]) || echo 'not in front: $c'" }
            'key' { $sh += "ok && input keyevent KEYCODE_$($w[1]) || echo 'not in front: $c'" }
            'home' { $sh += 'ok && input keyevent KEYCODE_HOME' }
            'front' { $sh += "am start -n $RV_ACTIVITY > /dev/null" }
            'shot' { $shots += $w[1]; $sh += "ok && screencap -p /data/local/tmp/rf2_$($w[1]).png || echo 'not in front: $c'" }
            'log' { $log = $true }
            default { "what is '$($w[0])'?" }
        }
    }
    if ($Do) { & $RV_ADB -s $s shell ($sh -join "`n") }
    foreach ($n in $shots) {
        $png = Join-Path $RV_ROOT "captures\$n.png"
        & $RV_ADB -s $s pull "/data/local/tmp/rf2_$n.png" $png 2>&1 | Out-Null
        & $RV_ADB -s $s shell rm -f "/data/local/tmp/rf2_$n.png"
        if (Test-Path $png) { ffmpeg -hide_banner -loglevel error -y -i $png -vf 'scale=1500:-2:flags=lanczos' -q:v 3 ($png -replace '\.png$', '.jpg'); Remove-Item $png }
    }
    if ($log) {
        $p = Get-RvPid $s
        if ($p) { & $RV_ADB -s $s logcat -d --pid=$p -v time 2>$null | Select-String 'RAVEFORM2|FATAL|SDL' | ForEach-Object { $_.Line -replace '^\S+\s', '' } | Select-Object -Last $Lines }
        else { 'not running; the last crash:'; & $RV_ADB -s $s logcat -d -b crash -v brief 2>$null | Select-Object -Last $Lines }
    }
    if (-not $Hold) { Stop-RvApp $s }
} finally { if (-not $Hold) { Exit-RvDeviceLock $lock } }
