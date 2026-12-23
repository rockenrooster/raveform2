# The game on this project's emulator (scripts\emulator.ps1 boots it).
#   scripts\emu.ps1 [-Install] [-Start] [-A '--scene ...'] [-Do 'tap 1200 900; wait 2; shot a; swipe 300 800 600 800 900; key BACK; home; front; log']
param([switch]$Install, [switch]$Start, [string]$A = '', [string]$Do = '', [int]$Port = 5570, [int]$Lines = 25)
. "$PSScriptRoot\env.ps1"
$s = "emulator-$Port"
if ($Install) { & $RV_ADB -s $s install -r -t (Join-Path $RV_ROOT 'build\apk\emulator.apk') | Select-Object -Last 1 }
if ($Start) {
    & $RV_ADB -s $s shell am force-stop $RV_APP_ID
    $cmd = "am start -W -n $RV_APP_ID/.RaveformActivity" + $(if ($A) { " --es args '$A'" } else { '' })
    & $RV_ADB -s $s shell $cmd | Select-String 'Status|TotalTime|Error' | ForEach-Object { $_.Line }
}
foreach ($c in ($Do -split ';')) {
    $w = @($c.Trim() -split '\s+')
    switch ($w[0]) {
        '' { }
        'wait' { Start-Sleep -Milliseconds ([int]([double]$w[1] * 1000)) }
        'tap' { & $RV_ADB -s $s shell input tap $w[1] $w[2] }
        'swipe' { & $RV_ADB -s $s shell input swipe $w[1] $w[2] $w[3] $w[4] $w[5] }
        'key' { & $RV_ADB -s $s shell input keyevent "KEYCODE_$($w[1])" }
        'home' { & $RV_ADB -s $s shell input keyevent KEYCODE_HOME }
        'front' { & $RV_ADB -s $s shell am start -n "$RV_APP_ID/.RaveformActivity" | Out-Null }
        'shot' {
            $png = Join-Path $RV_ROOT "captures\$($w[1]).png"
            cmd /c "`"$RV_ADB`" -s $s exec-out screencap -p > `"$png`""
            ffmpeg -hide_banner -loglevel error -y -i $png -vf 'scale=1500:-2:flags=lanczos' -q:v 3 ($png -replace '\.png$', '.jpg'); Remove-Item $png
        }
        'log' {
            $p = "$(& $RV_ADB -s $s shell pidof $RV_APP_ID)".Trim()
            if ($p) { & $RV_ADB -s $s logcat -d --pid=$p -v brief 2>$null | Select-String -Pattern 'RAVEFORM2|FATAL|SDL' | ForEach-Object { $_.Line } | Select-Object -Last $Lines }
            else { 'not running; the last crash:'; & $RV_ADB -s $s logcat -d -b crash -v brief 2>$null | Select-Object -Last $Lines }
        }
        default { "what is '$($w[0])'?" }
    }
}
