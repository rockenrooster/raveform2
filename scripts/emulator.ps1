# This project's own Android emulator, without a window or sound.
#   scripts\emulator.ps1            boot it (made on first use from the installed Android 15 image) and wait until it is up
#   scripts\emulator.ps1 -Stop      shut it down (only this one)
param([switch]$Stop, [int]$Port = 5570)
. "$PSScriptRoot\env.ps1"
$name = 'Raveform2_API35'
$sdk = Join-Path $env:LOCALAPPDATA 'Android\Sdk'
$serial = "emulator-$Port"
if ($Stop) { & $RV_ADB -s $serial emu kill; return }
$avd = Join-Path $env:USERPROFILE ".android\avd\$name.avd"
if (-not (Test-Path $avd)) {
    'no' | & (Join-Path $sdk 'cmdline-tools\latest\bin\avdmanager.bat') create avd -n $name -k 'system-images;android-35;google_apis;x86_64' -d pixel_7 | Select-Object -Last 2
    $ini = Join-Path $avd 'config.ini'
    $keep = Get-Content $ini | Where-Object { $_ -notmatch '^(hw\.gpu\.|hw\.ramSize|hw\.cpu\.ncore|hw\.keyboard=|hw\.initialOrientation|disk\.dataPartition\.size)' }
    ($keep + @('hw.gpu.enabled=yes', 'hw.gpu.mode=host', 'hw.ramSize=3072', 'hw.cpu.ncore=4', 'hw.keyboard=yes', 'hw.initialOrientation=landscape', 'disk.dataPartition.size=4G')) | Set-Content $ini
}
if (-not ((& $RV_ADB devices) -match "^$serial\s")) {
    $log = Join-Path $RV_ROOT 'build\emulator.log'
    # Its four virtual cores boot badly when four real ones are all it may touch: free while it boots, held to ours after.
    $me = Get-Process -Id $PID; $mask = $me.ProcessorAffinity
    $me.ProcessorAffinity = [IntPtr]([int64][math]::Pow(2, [Environment]::GetEnvironmentVariable('NUMBER_OF_PROCESSORS')) - 1)
    Start-Process -FilePath (Join-Path $sdk 'emulator\emulator.exe') -ArgumentList '-avd', $name, '-port', $Port, '-no-window', '-no-audio', '-no-boot-anim', '-no-snapshot', '-gpu', 'host', '-feature', 'Vulkan' `
        -WindowStyle Hidden -RedirectStandardOutput $log -RedirectStandardError "$log.err" | Out-Null
    $me.ProcessorAffinity = $mask
}
$until = (Get-Date).AddSeconds(420)
while ((Get-Date) -lt $until) {
    # Up means: said so, and the services an installation needs answer.
    $r = "$(& $RV_ADB -s $serial shell 'getprop sys.boot_completed; service check notification; service check package; service check mount; service check activity' 2>&1)"
    if ($r -match '^\s*1\b' -and $r -notmatch 'not found|offline|error') { Start-Sleep -Seconds 5; break }
    Start-Sleep -Seconds 3
}
Get-CimInstance Win32_Process -Filter "Name like 'qemu-system%'" | Where-Object { $_.CommandLine -match $name } | ForEach-Object {
    (Get-Process -Id $_.ProcessId).ProcessorAffinity = (Get-Process -Id $PID).ProcessorAffinity  # only this one: others may be running
}
"$serial up: $(& $RV_ADB -s $serial shell getprop ro.build.version.release), Vulkan $(& $RV_ADB -s $serial shell getprop ro.hardware.vulkan)"
