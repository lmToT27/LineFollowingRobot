#pragma once
#include "Follower.h"

void beginRunTrace();
void resetRunTrace();
void recordRunSample(uint32_t now, uint32_t activeUs, const LineReading &line, WheelCommand applied);
void pollRunTrace();
