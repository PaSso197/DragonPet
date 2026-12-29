#pragma once
#include "Monitor.h"
inline const char* reasonFor(int buttons, int matches, bool failed, PetState ui) {
    if (buttons<0) return "NO_TREE";
    if (buttons>500) return "LIMIT";
    if (failed) return "READ_ERROR";
    if (matches==0) return "NO_MATCH";
    if (matches>1) return "MULTIPLE";
    return ui==PetState::Unknown?"UNMAPPED":"OK";
}
inline bool expired(Tick now, Tick sampled) {
    return !sampled || (now>=sampled && now-sampled>8500);
}
