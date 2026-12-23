# Compiles the shaders the APKs embed (shaders\spv) with this PC's Vulkan SDK, if they have changed. Commit them with the shaders, and try
# the APK on a phone. Why GitHub does not compile them itself: cmake\Shaders.cmake.   scripts\shaders.ps1 [-Force]
param([switch]$Force)
. "$PSScriptRoot\env.ps1"
$check = @'
include(${ROOT}/cmake/Shaders.cmake)
rv_shader_sources(${ROOT} now)
set(made "")
if(EXISTS ${ROOT}/shaders/spv/SOURCES)
  file(READ ${ROOT}/shaders/spv/SOURCES made)
  string(REPLACE "\r" "" made "${made}")
endif()
if(NOT now STREQUAL made)
  message(FATAL_ERROR "stale")
endif()
'@
$f = Join-Path $RV_ROOT 'build\shader-check.cmake'; New-Item -ItemType Directory -Force (Split-Path $f) | Out-Null; Set-Content $f $check
$root = $RV_ROOT -replace '\\', '/'
& $RV_CMAKE "-DROOT=$root" -P $f 2>&1 | Out-Null
if ($LASTEXITCODE -eq 0 -and -not $Force) { return }
& $RV_CMAKE "-DGLSLC=$RV_VKSDK/Bin/glslc.exe" "-DDIS=$RV_VKSDK/Bin/spirv-dis.exe" -P (Join-Path $RV_ROOT 'cmake\Shaders.cmake')
if ($LASTEXITCODE -ne 0) { throw 'shaders failed' }
