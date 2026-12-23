# One shared phone: install, run, read, picture. It takes the phone's lock, never launches over someone else's app and stops only
# this game.   scripts\phone.ps1 [-Serial moto] [-Install] [-A '--scene look --seconds 15'] [-Wait 25] [-Shot name] [-ShotAt 10] [-Keep]
param([string]$Serial = 'moto', [switch]$Install, [ValidateSet('dev', 'debug', 'release')][string]$Config = 'dev', [string]$A = '', [int]$Wait = 0,
      [string]$Shot = '', [string]$Apk = '', [int]$LockWait = 600, [int]$ShotAt = 8, [switch]$Keep, [string]$Filter = 'RVBENCH|ERROR|WARN|lacquer|vulkan|screen|exit|life|sound|FATAL|signal')
. "$PSScriptRoot\env.ps1"
$s = Resolve-RvSerial $Serial
Assert-RvDevice $s
$lock = Enter-RvDeviceLock $s -WaitSeconds $LockWait
try {
    if ($Install) {
        $file = if ($Apk) { $Apk } else { Join-Path $RV_ROOT "android\app\build\outputs\apk\$Config\app-$Config.apk" }
        & $RV_ADB -s $s install -r -t $file | Select-Object -Last 1
        if ($LASTEXITCODE -ne 0) { throw 'install failed' }
    }
    if ($Wait -gt 0) {
        $p = Start-RvApp $s $A
        Write-Host "[phone] running, pid $p"
        $end = (Get-Date).AddSeconds($Wait)
        $shotAt = (Get-Date).AddSeconds($ShotAt)
        $done = $false
        while ((Get-Date) -lt $end -and (Get-RvPid $s)) {
            Start-Sleep -Milliseconds 700
            if ($Shot -and -not $done -and (Get-Date) -ge $shotAt) {
                $png = Join-Path $RV_ROOT "captures\$Shot.png"
                cmd /c "`"$RV_ADB`" -s `"$s`" exec-out screencap -p > `"$png`""
                ffmpeg -hide_banner -loglevel error -y -i $png -vf 'scale=1500:-2:flags=lanczos' -q:v 3 ($png -replace '\.png$', '.jpg'); Remove-Item $png
                $done = $true
            }
        }
        & $RV_ADB -s $s logcat -d --pid=$p -v brief 2>$null | Select-String -Pattern $Filter | ForEach-Object { $_.Line -replace '^\w/\w+\s*\(\s*\d+\):\s', '' } | Select-Object -Last 40
        if (-not $Keep) { Stop-RvApp $s }
    }
} finally { Exit-RvDeviceLock $lock }
