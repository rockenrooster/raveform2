#pragma once
#include "core/base.h"
namespace rv {
// RGBA8 pixels (top row first) into an RGB PNG file; stored deflate blocks: quick to write, shrunk by the tools afterwards.
bool writePng(const char* path, const u8* rgba, int w, int h);
}  // namespace rv
