# The platform libraries, at pinned commits: the first RAVEFORM's checkouts when they are there, the public repositories otherwise.
#   scripts\fetch-deps.ps1
. "$PSScriptRoot\env.ps1"
$tp = Join-Path $RV_ROOT 'third_party'
$old = Join-Path (Split-Path $RV_ROOT) 'Raveform\third_party'
New-Item -ItemType Directory -Force $tp | Out-Null
$pins = @(
    @('SDL', 'https://github.com/libsdl-org/SDL.git', 'release-3.4.20', 'f00dc919ca35b9756316e86c4777392de442f9b2', 'include\SDL3\SDL.h'),
    @('volk', 'https://github.com/zeux/volk.git', 'vulkan-sdk-1.4.363.0', '54fc0d7a72887cbfc5b030d26897b2b40ac53fb8', 'volk.c'),
    @('enet', 'https://github.com/lsalzman/enet.git', 'v1.3.18', '2662c0de09e36f2a2030ccc2c528a3e4c9e8138a', 'include\enet\enet.h')
)
foreach ($p in $pins) {
    $name, $url, $tag, $commit, $probe = $p
    $dst = Join-Path $tp $name
    if (Test-Path (Join-Path $dst $probe)) { Write-Host "[deps] $name is here"; continue }
    $src = Join-Path $old $name
    if (Test-Path (Join-Path $src '.git')) { git clone --quiet --no-hardlinks $src $dst } else { git clone --quiet --depth 1 --branch $tag $url $dst }
    $head = "$(git -C $dst rev-parse HEAD)".Trim()
    if ($head -ne $commit) { throw "[deps] $name is at $head, not $commit" }
    Write-Host "[deps] $name $tag"
}
$vh = Join-Path $tp 'vulkan-headers\include'
if (-not (Test-Path (Join-Path $vh 'vulkan\vulkan.h'))) {
    $from = @((Join-Path $old 'vulkan-headers\include'), "$env:VULKAN_SDK\Include") | Where-Object { Test-Path (Join-Path $_ 'vulkan\vulkan.h') } | Select-Object -First 1
    if (-not $from) { throw '[deps] no Vulkan headers: install the Vulkan SDK' }
    New-Item -ItemType Directory -Force $vh | Out-Null
    Copy-Item (Join-Path $from 'vulkan'), (Join-Path $from 'vk_video') $vh -Recurse
}
Write-Host '[deps] done'
