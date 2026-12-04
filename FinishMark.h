#pragma once
#include <stdint.h>

enum class MarkRun { Race, TeachCrossing, TeachFinish };

// Bound the duration by the adjacent sample times. One black sample alone
// establishes no positive lower bound. References are kept across motor runs.
class FinishMark {
public:
  void begin(MarkRun kind) { run = kind; interrupt(); }
  void interrupt() { armed = onBar = candidate = false; whiteSamples = 0; }

  bool update(bool bar, bool white, uint32_t now, unsigned confirmSamples) {
    if (bar) {
      if (!onBar && armed) {
        before = previous;
        first = now;
        onBar = true;
      }
      last = now;
      candidate = false;
      whiteSamples = 0;
    } else {
      if (onBar) {
        current = {last - first, now - before};
        onBar = false;
        if (run == MarkRun::TeachCrossing) {
          collect(crossing, hasCrossing);
          return true;
        }
        candidate = white;
      }
      if (!white) {
        candidate = false;
        whiteSamples = 0;
      }
      if (candidate && ++whiteSamples >= confirmSamples) {
        candidate = false;
        if (run == MarkRun::TeachFinish) {
          collect(finish, hasFinish);
          return true;
        }
        if (run == MarkRun::Race && ready() && current.low <= finish.high &&
            current.high >= finish.low && current.high < crossing.low) return true;
      }
      armed = true;
    }
    previous = now;
    return false;
  }

  bool ready() const { return hasFinish && hasCrossing && finish.high < crossing.low; }

private:
  struct Interval { uint32_t low, high; };
  void collect(Interval &ref, bool &present) {
    if (!present || current.low < ref.low) ref.low = current.low;
    if (!present || current.high > ref.high) ref.high = current.high;
    present = true;
  }
  MarkRun run = MarkRun::Race;
  bool armed = false, onBar = false, candidate = false;
  bool hasFinish = false, hasCrossing = false;
  unsigned whiteSamples = 0;
  uint32_t previous, before, first, last;
  Interval current{}, crossing{}, finish{};
};
