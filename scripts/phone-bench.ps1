# One turn on the shared phone, several measurements: install, then each run in -Runs ("name|app arguments").
#   scripts\phone-bench.ps1 -Apk build\apk\game.apk -Runs 't1|--scene look --seconds 10 --tier 1','...' [-LockWait 600]
param([string]$Serial = 'moto', [string]$Apk = '', [Parameter(Mandatory)][string[]]$Runs, [int]$LockWait = 600, [int]$Each = 45, [switch]$Shots, [double]$ShotAt = 3.2)
. "$PSScriptRoot\env.ps1"
$s = Resolve-RvSerial $Serial
Assert-RvDevice $s
$lock = Enter-RvDeviceLock $s -WaitSeconds $LockWait
try {
    Write-Host "[phone] our turn, $(Get-Date -Format HH:mm:ss)"
    if ($Apk) {
        $file = if ([IO.Path]::IsPathRooted($Apk)) { $Apk } else { Join-Path $RV_ROOT $Apk }
        & $RV_ADB -s $s install -r -t $file | Select-Object -Last 1
        if ($LASTEXITCODE -ne 0) { throw 'install failed' }
    }
    foreach ($r in $Runs) {
        $name, $a = $r -split '\|', 2
        $p = Start-RvApp $s $a
        $end = (Get-Date).AddSeconds($Each); $shot = -not $Shots; $from = Get-Date
        while ((Get-Date) -lt $end -and (Get-RvPid $s)) {
            Start-Sleep -Milliseconds 600
            if (-not $shot -and ((Get-Date) - $from).TotalSeconds -gt $ShotAt -and (Get-RvForegroundPackage $s) -eq $RV_APP_ID) {
                $png = Join-Path $RV_ROOT "captures\phone_$name.png"
                cmd /c "`"$RV_ADB`" -s `"$s`" exec-out screencap -p > `"$png`""
                ffmpeg -hide_banner -loglevel error -y -i $png -vf 'scale=1500:-2:flags=lanczos' -q:v 3 ($png -replace '\.png$', '.jpg'); Remove-Item $png
                $shot = $true
            }
        }
        $log = & $RV_ADB -s $s logcat -d --pid=$p -v brief 2>$null
        $lines = $log | Select-String -Pattern 'RVBENCH|ERROR|FATAL|signal|lacquer: display|vulkan: Adr|sound' | ForEach-Object { $_.Line -replace '^\w/\w+\s*\(\s*\d+\):\s', '' }
        "== $name"
        $lines | Select-Object -Last 12
        Stop-RvApp $s
        Set-Content -Path $lock -Value "raveform2 $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
    }
} finally { Exit-RvDeviceLock $lock; Write-Host "[phone] done, $(Get-Date -Format HH:mm:ss)" }
