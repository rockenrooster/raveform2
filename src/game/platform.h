#pragma once
// The few things that differ between Android and the desktop.
#include "core/base.h"
struct SDL_Window;
namespace rv::platform {
bool android();
void init(SDL_Window* w);
void haptic(int kind);                      // 0 tick, 1 knock, 2 hit, 3 flip, 4 the drop, 5 rewind
float refreshRate(SDL_Window* w);
void cutout(float ltrb[4]);         // pixels the camera takes at each edge
void wifi(bool on);                    // two players: broadcasts get in, the radio stays awake
void requestRefreshRate(float hz);
// Releases: the newest one's build number (0: not known), the share of it downloaded (-1: not under way), and go.
void checkForUpdate();
int updateFound();
void newest(int build);                     // it is this one
float updateProgress();
void startUpdate();
void surfaceHeld();                         // the renderer has the surface again
void surfaceReleased();                     // it let go: Android may destroy it
int pinToFastCores();                       // this thread onto the big cores; how many there are
void dataPath(const char* name, char* out, size_t n);    // a file of ours that lasts
void outputPath(const char* name, char* out, size_t n);  // a file for us to look at (adb pull)
}  // namespace rv::platform
