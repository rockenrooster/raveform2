#!/usr/bin/env bash
# The platform libraries at pinned commits, on Linux (the release workflow). The same pins as scripts/fetch-deps.ps1: change both.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TP="$ROOT/third_party"
mkdir -p "$TP"
pinned() {  # name url tag commit
    local dst="$TP/$1" head
    [ -d "$dst/.git" ] || git clone --quiet --depth 1 --branch "$3" --single-branch "$2" "$dst"
    head="$(git -C "$dst" rev-parse HEAD)"
    [ "$head" = "$4" ] || { echo "[deps] $1 is at $head, not $4 ($3)" >&2; exit 1; }
    echo "[deps] $1 $3"
}
pinned SDL https://github.com/libsdl-org/SDL.git release-3.4.20 f00dc919ca35b9756316e86c4777392de442f9b2
pinned volk https://github.com/zeux/volk.git vulkan-sdk-1.4.363.0 54fc0d7a72887cbfc5b030d26897b2b40ac53fb8
pinned enet https://github.com/lsalzman/enet.git v1.3.18 2662c0de09e36f2a2030ccc2c528a3e4c9e8138a
VH="$TP/vulkan-headers/include"
if [ ! -f "$VH/vulkan/vulkan.h" ]; then
    pinned vulkan-headers/source https://github.com/KhronosGroup/Vulkan-Headers.git vulkan-sdk-1.4.363.0 6802bb4733b63ed5efd3adb308a6c885ef180ea1
    mkdir -p "$VH"
    cp -R "$TP/vulkan-headers/source/include/vulkan" "$TP/vulkan-headers/source/include/vk_video" "$VH/"
fi
echo "[deps] done"
