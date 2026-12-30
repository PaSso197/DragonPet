#pragma once
#include "PetMachine.h"
namespace overlay {
void connectionStatus(LinkState status);
bool open();
void close();
void setPose(Pose p,bool coding);
void toggle();
void toggleMotion();
void toggleDemo();
void testBlink();
void reset();
void check();
void editMode();
void refreshPanel();
void runLoop();
}
