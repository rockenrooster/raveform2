# B2B over the real Wi-Fi: a phone opens the booth, this PC joins it (no window, no sound), bots at both ends.
#   scripts\two-phone.ps1 [-Serial moto] [-Seconds 60] [-Record 1] [-LockWait 600]      (both built from the same commit)
param([string]$Serial = 'moto', [int]$Seconds = 60, [int]$Record = 1, [int]$LockWait = 600, [string]$Apk = '', [string]$Extra = '', [switch]$Shot)  # -Shot: a picture halfway (its copy over the same Wi-Fi makes both wait)
. "$PSScriptRoot\env.ps1"
$s = Resolve-RvSerial $Serial
Assert-RvDevice $s
$ip = "$(& $RV_ADB -s $s shell ip -f inet addr show wlan0)"
if ($ip -notmatch 'inet (\d+\.\d+\.\d+\.\d+)') { throw 'the phone has no Wi-Fi address' }
$ip = $Matches[1]
$dir = Join-Path $RV_ROOT 'build\two'; New-Item -ItemType Directory -Force $dir | Out-Null
Copy-Item (Join-Path $RV_ROOT 'build\dev\raveform2.exe') (Join-Path $dir 'rf2.exe') -Force
$lock = Enter-RvDeviceLock $s -WaitSeconds $LockWait
try {
    Write-Host "[phone] our turn, $(Get-Date -Format HH:mm:ss), at $ip"
    if ($Apk) { & $RV_ADB -s $s install -r -t (Join-Path $RV_ROOT $Apk) | Select-Object -Last 1 }
    $p = Start-RvApp $s "--net host --bot steady --fresh --seed 5 --record $Record $Extra"
    Start-Sleep 5
    $j = Start-Process -FilePath (Join-Path $dir 'rf2.exe') -ArgumentList "--offscreen --silent --fresh --flow --bot steady --res 960x432 --tier 0 --seconds $Seconds --net join:$ip --seed 9" `
        -WorkingDirectory $dir -WindowStyle Hidden -PassThru -RedirectStandardOutput "$dir\join.log" -RedirectStandardError "$dir\join.err"
    Start-Sleep ([math]::Max(8, $Seconds * 0.6))
    if ($Shot -and (Get-RvForegroundPackage $s) -eq $RV_APP_ID) {
        $png = Join-Path $RV_ROOT 'captures\phone_b2b.png'
        cmd /c "`"$RV_ADB`" -s `"$s`" exec-out screencap -p > `"$png`""
        ffmpeg -hide_banner -loglevel error -y -i $png -vf 'scale=1500:-2:flags=lanczos' -q:v 3 ($png -replace '\.png$', '.jpg'); Remove-Item $png
    }
    if (-not $j.WaitForExit(($Seconds + 40) * 1000)) { Stop-Process -Id $j.Id -Force; 'stopped the PC side by force' }
    '== the phone (host)'
    & $RV_ADB -s $s logcat -d --pid=$p -v brief 2>$null | Select-String 'net:|FATAL|signal' | ForEach-Object { $_.Line -replace '^\w/\w+\s*\(\s*\d+\):\s', '' } | Select-Object -Last 14
    '== this PC (guest)'
    Get-Content "$dir\join.log", "$dir\join.err" | Select-String 'net:|ERROR' | Select-Object -Last 14 | ForEach-Object { $_.Line }
    Stop-RvApp $s
} finally { Exit-RvDeviceLock $lock; Write-Host "[phone] done, $(Get-Date -Format HH:mm:ss)" }
