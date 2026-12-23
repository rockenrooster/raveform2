# Dot-source this from every script. It sets the per-process environment for RAVEFORM 2 builds and device runs.
# It never changes system or user settings. Adapted from RAVEFORM's.

$ErrorActionPreference = 'Stop'

$RV_ROOT     = Split-Path -Parent $PSScriptRoot
$RV_JDK      = 'C:\Program Files\Eclipse Adoptium\jdk-17.0.21.9-hotspot'   # java on PATH is an old shim
$RV_VKSDK    = 'C:\VulkanSDK\1.4.363.0'                                    # only for glslangValidator
$RV_CMAKE    = 'C:\Program Files\CMake\bin\cmake.exe'                      # PATH cmake is an MSYS2 build
$RV_GIT      = 'C:\Program Files\Git\cmd\git.exe'                          # PATH git is an MSYS2 build
$RV_SDK      = if ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { "$env:LOCALAPPDATA\Android\Sdk" }
$RV_NDK      = Join-Path $RV_SDK 'ndk\29.0.14206865'
$RV_ADB      = Join-Path $RV_SDK 'platform-tools\adb.exe'
# RV_APP_ID_SUFFIX (e.g. .dev, as android/app/build.gradle reads it): the device scripts drive a dev build installed beside
# a GitHub build (another signature) instead of replacing it.
$RV_APP_ID   = 'dev.raveform2.game' + $env:RV_APP_ID_SUFFIX
$RV_ACTIVITY = "$RV_APP_ID/dev.raveform2.game.RaveformActivity"
$RV_LOCKS    = 'D:\Stuff\DevFolder\Android_Games\Raveform\captures\locks'  # shared with RAVEFORM's sessions

foreach ($p in @($RV_JDK, $RV_CMAKE, $RV_GIT, $RV_NDK, $RV_ADB)) {
    if (-not (Test-Path $p)) { throw "Missing tool: $p" }
}

# --- CPU limit (owner's rule: anything this project runs on the PC uses at most 4 CPU cores) ----------------
# This PowerShell process is confined to one logical CPU on each of 4 physical cores of one L3 domain; every
# process it starts inherits that. Builds also limit their own jobs ($RV_JOBS). Per process only.
$RV_JOBS = 4
if (-not ('RvCpuTopology' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class RvCpuTopology {
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool GetLogicalProcessorInformation(IntPtr buffer, ref uint length);
    public static void Read(List<ulong> cores, List<ulong> l3) {
        uint len = 0;
        GetLogicalProcessorInformation(IntPtr.Zero, ref len);
        if (len == 0) return;
        IntPtr buf = Marshal.AllocHGlobal((int)len);
        try {
            if (!GetLogicalProcessorInformation(buf, ref len)) return;
            int size = IntPtr.Size == 8 ? 32 : 24;
            int unionOffset = IntPtr.Size == 8 ? 16 : 8;
            for (int off = 0; off + size <= (int)len; off += size) {
                ulong mask = (ulong)Marshal.ReadIntPtr(buf, off).ToInt64();
                int relation = Marshal.ReadInt32(buf, off + IntPtr.Size);
                if (relation == 0) cores.Add(mask);
                else if (relation == 2 && Marshal.ReadByte(buf, off + unionOffset) == 3) l3.Add(mask);
            }
        } finally { Marshal.FreeHGlobal(buf); }
    }
}
'@
}

function Get-RvCpuMask([int]$Cores = $RV_JOBS) {
    $coreMasks = [System.Collections.Generic.List[uint64]]::new()
    $l3Masks = [System.Collections.Generic.List[uint64]]::new()
    [RvCpuTopology]::Read($coreMasks, $l3Masks)
    if ($coreMasks.Count -eq 0) { return [uint64]0 }
    $domains = if ($l3Masks.Count) { @($l3Masks) } else { @([uint64]::MaxValue) }
    for ($d = $domains.Count - 1; $d -ge 0; --$d) {
        $inDomain = @($coreMasks | Where-Object { ($_ -band $domains[$d]) -eq $_ })
        if ($inDomain.Count -lt $Cores) { continue }
        [uint64]$mask = 0
        foreach ($core in ($inDomain | Select-Object -Last $Cores)) {
            for ($bit = 0; $bit -lt 64; ++$bit) {
                if (($core -shr $bit) -band 1) { $mask = $mask -bor ([uint64]1 -shl $bit); break }
            }
        }
        return $mask
    }
    return [uint64]0
}

$RV_CPU_MASK = Get-RvCpuMask
$rvSelf = [System.Diagnostics.Process]::GetCurrentProcess()
[uint64]$rvCurrent = $rvSelf.ProcessorAffinity.ToInt64()
$rvBits = 0; for ($b = 0; $b -lt 64; ++$b) { if (($rvCurrent -shr $b) -band 1) { ++$rvBits } }
if ($RV_CPU_MASK -ne 0 -and $rvBits -gt $RV_JOBS) {
    $rvSelf.ProcessorAffinity = [IntPtr]::new([int64]$RV_CPU_MASK)  # never widened if already narrower
}
$RV_CPU_MASK = [uint64]$rvSelf.ProcessorAffinity.ToInt64()

$env:JAVA_HOME    = $RV_JDK
$env:VULKAN_SDK   = $RV_VKSDK
$env:ANDROID_HOME = $RV_SDK

# The owner's ~/.gitconfig points http.sslcainfo at a missing file: HTTPS uses the Windows store, per call.
function Invoke-RvGit {
    & $RV_GIT -c http.sslBackend=schannel -c advice.detachedHead=false @args
    if ($LASTEXITCODE -ne 0) { throw "git $($args -join ' ') failed ($LASTEXITCODE)" }
}

# Known test devices: a name and the hardware serials it may be; the first attached wins.
$RV_DEVICES = @{
    moto    = @('serial')                                 # Motorola One 5G Ace, 60 Hz: the contract's floor
    moto2   = @('serial')
    tablet  = @('serial', 'serial', 'serial')  # Galaxy Tab A11+, 90 Hz
    op12r   = @('serial')                                   # OnePlus 12R, 120 Hz (usually over Wi-Fi)
    fire    = @('serial')                           # Fire 7 (2022): report only
}

# The hardware serial (ro.serialno) behind an adb serial (USB serials are already hardware serials).
$RV_DEVICE_IDS = @{}
function Get-RvDeviceId {
    param([Parameter(Mandatory)][string]$Serial)
    if ($Serial -notmatch '[:]|_adb-tls-connect') { return $Serial }
    if (-not $RV_DEVICE_IDS.ContainsKey($Serial)) {
        $id = "$(& $RV_ADB -s $Serial shell getprop ro.serialno 2>$null)".Trim()
        $RV_DEVICE_IDS[$Serial] = if ($id) { $id } else { $Serial -replace '[^\w.-]', '_' }
    }
    return $RV_DEVICE_IDS[$Serial]
}

# The adb serial for a device name or hardware serial: USB first, else a Wi-Fi transport whose ro.serialno
# matches, else one found by mDNS and connected. An ip:port given directly is returned as is.
function Resolve-RvSerial {
    param([string]$NameOrSerial)
    if ($NameOrSerial -match ':') { return $NameOrSerial }
    $wanted = @(if ($RV_DEVICES.ContainsKey($NameOrSerial)) { $RV_DEVICES[$NameOrSerial] } else { $NameOrSerial })
    $attached = @(& $RV_ADB devices 2>$null | Select-Object -Skip 1 |
        Where-Object { $_ -match '^(.+?)\s+device$' } | ForEach-Object { ($_ -replace '\s+device$', '') })  # (a name may hold a space: "adb-... (2)._adb-tls...")
    foreach ($w in $wanted) { if ($attached -contains $w) { return $w } }
    $wifi = @($attached | Where-Object { $_ -match '[:]|_adb-tls-connect' })
    foreach ($w in $wanted) { foreach ($t in $wifi) { if ((Get-RvDeviceId $t) -eq $w) { return $t } } }
    $mdns = @(& $RV_ADB mdns services 2>$null)
    foreach ($w in $wanted) {
        $hit = $mdns | Where-Object { $_ -match "^adb-$([regex]::Escape($w))-\S*\s+_adb-tls-connect\._tcp\s+(\S+)" } |
            Select-Object -First 1
        if ($hit -and $hit -match '_adb-tls-connect\._tcp\s+(\S+)') {
            $addr = $Matches[1]
            & $RV_ADB connect $addr 2>&1 | Out-Null
            if ((& $RV_ADB -s $addr get-state 2>$null) -eq 'device') { Write-Host "[device] $w over Wi-Fi at $addr"; return $addr }
        }
    }
    return $wanted[0]
}

function Assert-RvDevice {
    param([Parameter(Mandatory)][string]$Serial)
    $state = (& $RV_ADB -s $Serial get-state 2>$null)
    if ($state -ne 'device') { throw "device $Serial is not attached (adb state: '$state')" }
}

function Get-RvForegroundPackage {
    param([Parameter(Mandatory)][string]$Serial)
    $line = (& $RV_ADB -s $Serial shell "dumpsys activity activities | grep -E 'mResumedActivity|topResumedActivity'") |
        Select-Object -First 1
    if ($line -match 'u0 ([\w\.]+)/') { return $Matches[1] }
    return ''
}

function Get-RvHomePackage {
    param([Parameter(Mandatory)][string]$Serial)
    $line = (& $RV_ADB -s $Serial shell 'cmd package resolve-activity --brief -a android.intent.action.MAIN -c android.intent.category.HOME') |
        Select-Object -Last 1
    return ($line -split '/')[0].Trim()
}

# --- Shared test devices: other sessions use the same phones ------------------------------------
function Test-RvDeviceFree {
    param([Parameter(Mandatory)][string]$Serial)
    $fg = Get-RvForegroundPackage $Serial
    return ($fg -eq '' -or $fg -eq (Get-RvHomePackage $Serial) -or $fg -eq $RV_APP_ID -or $fg -eq 'com.android.settings')  # Settings: the owner's wireless debugging page
}

function Wait-RvDeviceIdle {
    param([Parameter(Mandatory)][string]$Serial, [int]$QuietSeconds = 6, [int]$TimeoutSeconds = 300)
    $homePkg = Get-RvHomePackage $Serial
    $quietSince = $null
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    $announced = $false
    while ((Get-Date) -lt $deadline) {
        $fg = Get-RvForegroundPackage $Serial
        if ($fg -eq '' -or $fg -eq $homePkg -or $fg -eq $RV_APP_ID) {
            if (-not $quietSince) { $quietSince = Get-Date }
            if (((Get-Date) - $quietSince).TotalSeconds -ge $QuietSeconds) { return $true }
        } else {
            if (-not $announced) { Write-Host "[device] $Serial is in use ($fg in front); waiting"; $announced = $true }
            $quietSince = $null
        }
        Start-Sleep -Seconds 2
    }
    return $false
}

# Device lock in the folder RAVEFORM's sessions use: first word = owner, file time = age, 30 minutes.
function Enter-RvDeviceLock {
    param([Parameter(Mandatory)][string]$Serial, [string]$Name = 'raveform2', [int]$WaitSeconds = 600)
    $lock = Join-Path $RV_LOCKS "$(Get-RvDeviceId $Serial).lock"
    $deadline = (Get-Date).AddSeconds($WaitSeconds)
    while ($true) {
        if (Test-Path $lock) {
            $age = ((Get-Date) - (Get-Item $lock).LastWriteTime).TotalMinutes
            $owner = "$(Get-Content $lock -Raw)".Trim()
            if ($age -lt 30 -and $owner -notmatch "^$([regex]::Escape($Name))\b") {
                if ((Get-Date) -gt $deadline) { throw "[lock] $Serial is busy: '$owner' ($([int]$age) min old)" }
                Start-Sleep -Seconds 2
                continue
            }
        }
        New-Item -ItemType Directory -Force $RV_LOCKS | Out-Null
        Set-Content -Path $lock -Value "$Name $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
        return $lock
    }
}

function Exit-RvDeviceLock {
    param([string]$Lock)
    if ($Lock -and (Test-Path $Lock)) { Remove-Item $Lock -Force -ErrorAction SilentlyContinue }
}

function Get-RvPid {
    param([Parameter(Mandatory)][string]$Serial)
    return "$(& $RV_ADB -s $Serial shell pidof $RV_APP_ID)".Trim()
}

function Stop-RvApp {
    param([Parameter(Mandatory)][string]$Serial)
    & $RV_ADB -s $Serial shell am force-stop $RV_APP_ID | Out-Null
}

# Starts the activity fresh and returns its PID. Refuses when another app is in front.
# Screen on and keyguard (without a PIN) out of the way, so a launch is shown (and `am start -W` returns).
function Invoke-RvWake {
    param([Parameter(Mandatory)][string]$Serial)
    & $RV_ADB -s $Serial shell input keyevent KEYCODE_WAKEUP | Out-Null
    if ((& $RV_ADB -s $Serial shell 'dumpsys window') | Select-String 'isKeyguardShowing=true' -Quiet) {
        & $RV_ADB -s $Serial shell wm dismiss-keyguard | Out-Null
        Start-Sleep -Milliseconds 800
    }
}
# Awake and unlocked, or a clear error: a phone with a PIN cannot be unlocked from here (the owner unlocks it).
function Assert-RvUnlocked {
    param([Parameter(Mandatory)][string]$Serial)
    Invoke-RvWake $Serial
    $awake = [bool]((& $RV_ADB -s $Serial shell 'dumpsys power') | Select-String 'mWakefulness=Awake' -Quiet)
    $locked = [bool]((& $RV_ADB -s $Serial shell 'dumpsys window') | Select-String 'isKeyguardShowing=true' -Quiet)
    if (-not $awake -or $locked) { throw "$Serial stays asleep or locked (a PIN?): unlock it by hand, then run again" }
}

# Keeps a phone from sleeping (and so from locking) during a long run, without touching its settings: every 8 s it wakes
# the screen and sends a Shift key (user activity, which restarts the screen timeout), only while RAVEFORM 2 or the launcher
# is in front. Returns a job for Stop-RvKeepAwake.
function Start-RvKeepAwake {
    param([Parameter(Mandatory)][string]$Serial)
    return Start-Job -ScriptBlock {
        param($adb, $serial, $app)
        while ($true) {
            & $adb -s $serial shell input keyevent KEYCODE_WAKEUP 2>$null | Out-Null
            $line = (& $adb -s $serial shell "dumpsys activity activities | grep -E 'mResumedActivity|topResumedActivity'" 2>$null) | Select-Object -First 1
            $fg = if ("$line" -match 'u0 ([\w\.]+)/') { $Matches[1] } else { '' }
            $homePkg = ((& $adb -s $serial shell 'cmd package resolve-activity --brief -a android.intent.action.MAIN -c android.intent.category.HOME' 2>$null) | Select-Object -Last 1) -split '/' | Select-Object -First 1
            if ($fg -eq $app -or $fg -eq "$homePkg".Trim()) {
                & $adb -s $serial shell input keyevent KEYCODE_SHIFT_LEFT 2>$null | Out-Null
            }
            Start-Sleep -Seconds 8
        }
    } -ArgumentList $RV_ADB, $Serial, $RV_APP_ID
}
function Stop-RvKeepAwake {
    param($Job)
    if ($Job) { Stop-Job $Job -ErrorAction SilentlyContinue; Remove-Job $Job -Force -ErrorAction SilentlyContinue }
}

function Start-RvApp {
    param([Parameter(Mandatory)][string]$Serial, [string]$AppArgs = '')
    if (-not (Test-RvDeviceFree $Serial)) {
        throw "$Serial is in use by another app ($(Get-RvForegroundPackage $Serial)); not launching over it"
    }
    Invoke-RvWake $Serial
    Stop-RvApp $Serial
    $cmd = "timeout 25 am start -W -n $RV_ACTIVITY"  # (-W never returns when the app ends before its first frame)
    if ($AppArgs) { $cmd += " --es args '$AppArgs'" }
    & $RV_ADB -s $Serial shell $cmd | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "the app did not come up on $Serial (exit $LASTEXITCODE)" }
    Start-Sleep -Milliseconds 300
    return Get-RvPid $Serial
}
