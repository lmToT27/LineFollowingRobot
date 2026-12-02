#pragma once
#include "Follower.h"

void beginRunTrace();
bool takeTraceCalibrationRequest();
void resetRunTrace();
void recordRunSample(uint32_t now, uint32_t activeUs, const LineReading &line,
                     WheelCommand target, WheelCommand applied, const FollowerDiagnostic &control);
void publishLiveTrace(uint32_t now, uint32_t loopUs, uint8_t calibrationMode, bool preview,
                      bool paused, const LineReading &line, WheelCommand target,
                      WheelCommand applied, const FollowerDiagnostic &control);
void pollRunTrace(bool allowCommands = true);
