#pragma once
#include "Drive.h"
#include "LineSensors.h"
#include <stdint.h>

enum class DiagnosticMode { Observe, Follow, Pulse, Bench };
void beginDiagnostics();
void pollDiagnostics(uint32_t nowMs, bool motorAllowed, bool diagnosticSwitch, bool lineSwitch);
DiagnosticMode diagnosticMode();
bool takeDiagnosticReset();
WheelCommand diagnosticPulseTarget();
void cancelDiagnosticPulse();
void publishDiagnostics(uint32_t nowMs, uint32_t elapsedUs, int lineMode,
                        bool motorAllowed, bool paused, LineReading line,
                        WheelCommand target);
