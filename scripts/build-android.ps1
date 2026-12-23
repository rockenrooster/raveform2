# The APK, through the Gradle wrapper.   scripts\build-android.ps1 [-Config dev|debug|release] [-Emulator] [-Online]
# -Emulator builds for x86_64, into build\apk\emulator.apk.
param([ValidateSet('dev', 'debug', 'release')][string]$Config = 'dev', [switch]$Emulator, [switch]$Online)
. "$PSScriptRoot\env.ps1"
$task = ':app:assemble' + $Config.Substring(0, 1).ToUpper() + $Config.Substring(1)
$errorFile = Join-Path $RV_ROOT 'android\.gradle\hs_err_daemon.log'  # marks this project's own daemon (4 cores)
New-Item -ItemType Directory -Force (Split-Path $errorFile) | Out-Null
$a = @('--console=plain', '-q', "--max-workers=$RV_JOBS", "-Dorg.gradle.jvmargs=-Xmx2048m -Dfile.encoding=UTF-8 -XX:ActiveProcessorCount=$RV_JOBS -XX:ErrorFile=$errorFile")
if (-not $Online) { $a += '--offline' }
if ($Emulator) { $env:RV_ABIS = 'x86_64' } else { $env:RV_ABIS = 'arm64-v8a' }
Push-Location (Join-Path $RV_ROOT 'android')
try {
    $out = & .\gradlew.bat $task @a 2>&1
    if ($LASTEXITCODE -ne 0) {
        $out | ForEach-Object { "$_" } | Where-Object { $_ -match 'error|wrong|undefined|Execution failed|Could not|No cached|>' } | Select-Object -First 30
        throw "gradle failed ($LASTEXITCODE)"
    }
} finally { Pop-Location; $env:RV_ABIS = '' }
$apk = Join-Path $RV_ROOT "android\app\build\outputs\apk\$Config\app-$Config.apk"
Write-Host "[build] $apk ($([math]::Round((Get-Item $apk).Length / 1MB, 2)) MB)"
$copies = Join-Path $RV_ROOT 'build\apk'; New-Item -ItemType Directory -Force $copies | Out-Null
Copy-Item $apk (Join-Path $copies $(if ($Emulator) { 'emulator.apk' } else { "raveform2-$Config.apk" })) -Force
