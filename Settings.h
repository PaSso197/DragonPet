#pragma once
#include <windows.h>
namespace settings{
constexpr UINT closeLinked=WM_APP+93, editRequested=WM_APP+94;
bool linked();
bool toggleLink();
bool physics();
bool savePhysics(bool on);
int zoomPercent();
bool saveZoom(int value);
int rate();
bool saveRate(int fps);
int watch();
bool ensureWatch();
}
