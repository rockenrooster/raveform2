# Builds the Windows development build.   scripts\build.ps1 [-Config dev|debug] [-Target raveform2] [-Clean]
param([ValidateSet('dev', 'debug')][string]$Config = 'dev', [string]$Target = '', [switch]$Clean)
. "$PSScriptRoot\env.ps1"
$type = @{ dev = 'RelWithDebInfo'; debug = 'Debug' }[$Config]
$dir = Join-Path $RV_ROOT "build\$Config"
if ($Clean -and (Test-Path $dir)) { Remove-Item -Recurse -Force $dir }
if (-not (Test-Path (Join-Path $dir 'build.ninja'))) {
    & $RV_CMAKE -S $RV_ROOT -B $dir -G Ninja "-DCMAKE_BUILD_TYPE=$type" "-DCMAKE_MAKE_PROGRAM=$((Get-Command ninja).Source)" `
        "-DCMAKE_C_COMPILER=$((Get-Command clang).Source)" "-DCMAKE_CXX_COMPILER=$((Get-Command clang++).Source)" "-DCMAKE_ASM_COMPILER=$((Get-Command clang).Source)" | Select-Object -Last 4
    if ($LASTEXITCODE -ne 0) { throw "configure failed ($LASTEXITCODE)" }
}
$t = if ($Target) { @('--target') + ($Target -split ',') } else { @() }
$out = & $RV_CMAKE --build $dir --parallel $RV_JOBS @t 2>&1
if ($LASTEXITCODE -ne 0) {
    $root = ($RV_ROOT -replace '\\', '/') + '/'
    $out | ForEach-Object { "$_" } | Where-Object { $_ -match ': (fatal )?error|undefined symbol|: error:|error: ' -and $_ -notmatch '^C:\\Users.*clang' } |
        Select-Object -First 40 | ForEach-Object { $_.Replace($root, '') }
    throw 'build failed'
}
Write-Host "[build] ok: $dir"
