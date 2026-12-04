#pragma once
#include "Config.h"
#include "Follower.h"

// USB CDC is optional. The normal build needs no trace buffer or UART pins.
#if defined(USBCON) && defined(USBD_USE_CDC)
void beginTrace();
void startTrace();
uint8_t *traceStrengths();
void recordTrace(uint32_t sampleUs, FollowerMode mode, WheelCommand applied);
void serviceTrace(uint32_t ms, LineMode mode, bool ledOn);
#else
inline void beginTrace() {}
inline void startTrace() {}
inline uint8_t *traceStrengths() { return nullptr; }
inline void recordTrace(uint32_t, FollowerMode, WheelCommand) {}
inline void serviceTrace(uint32_t, LineMode, bool) {}
#endif
