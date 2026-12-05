#pragma once
#include "Config.h"
#include "Follower.h"

// USB CDC is optional. The normal build needs no trace buffer or UART pins.
#if defined(USBCON) && defined(USBD_USE_CDC)
void beginTrace();
void startTrace();
uint8_t *traceStrengths();
void recordTrace(uint32_t sampleUs, FollowerMode mode, WheelCommand applied);
void serviceTraceSerial(uint32_t nowMs, bool allowDump);
#else
inline void beginTrace() {}
inline void startTrace() {}
inline uint8_t *traceStrengths() { return nullptr; }
inline void recordTrace(uint32_t, FollowerMode, WheelCommand) {}
inline void serviceTraceSerial(uint32_t, bool) {}
#endif
