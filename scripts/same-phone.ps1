# Does the simulation give the same bits on a phone's ARM as on this PC? Runs `raveform2_headless same` on both and compares.
# (After an APK build of the same sources: it uses that build's folder.)   scripts\same-phone.ps1 [-Serial moto] [-Record n]
param([string]$Serial = 'moto', [int]$Record = 0, [int]$LockWait = 600)
. "$PSScriptRoot\env.ps1"
$dir = Get-ChildItem (Join-Path $RV_ROOT 'android\app\.cxx\RelWithDebInfo') -Directory | Sort-Object LastWriteTime | Select-Object -Last 1 | ForEach-Object { Join-Path $_.FullName 'arm64-v8a' }
& $RV_CMAKE --build $dir --target raveform2_headless -j $RV_JOBS | Select-String 'error|warning' | ForEach-Object Line
if ($LASTEXITCODE) { throw 'the tool does not build' }
$exe = Get-ChildItem (Join-Path $RV_ROOT 'android\app\build\intermediates\cxx\RelWithDebInfo') -Recurse -Filter raveform2_headless | Where-Object { $_.FullName -match 'arm64' } | Select-Object -First 1
if (-not $exe) { throw 'the built tool is nowhere to be found' }
$a = @('same') + @(if ($Record) { "$Record" })
$pc = @(& (Join-Path $RV_ROOT 'build\dev\raveform2_headless.exe') @a)
$s = Resolve-RvSerial $Serial
Assert-RvDevice $s
$lock = Enter-RvDeviceLock $s -WaitSeconds $LockWait
try {
    & $RV_ADB -s $s push $exe.FullName /data/local/tmp/rf2_same 2>&1 | Out-Null
    $phone = @(& $RV_ADB -s $s shell "chmod 755 /data/local/tmp/rf2_same; /data/local/tmp/rf2_same $($a -join ' '); rm -f /data/local/tmp/rf2_same" | ForEach-Object { "$_".TrimEnd() } | Where-Object { $_ })
} finally { Exit-RvDeviceLock $lock }
$bad = 0
for ($i = 0; $i -lt [math]::Max($pc.Count, $phone.Count); ++$i) {
    if ($pc[$i] -ne $phone[$i]) { if (++$bad -le 6) { "DIFFERENT  PC: $($pc[$i])   phone: $($phone[$i])" } } elseif (-not $Record) { "same  $($pc[$i])" }
}
"$($pc.Count) lines here, $($phone.Count) there, $bad different"
