#pragma once
#include <stdint.h>

// Directions are relative to the heading on first arrival at a junction.
enum Exit : uint8_t { Forward, Right, Back, Left, NoExit };
constexpr uint8_t exitBit(Exit dir) { return uint8_t(1U << dir); }

class JunctionRoute {
public:
  void reset() { depth = 0; returning = false; }
  void deadEnd() { returning = depth != 0; }

  Exit choose(uint8_t seen) {
    if (!seen) return NoExit;
    if ((seen & (seen - 1)) == 0) return first(seen); // A bend has only one exit.
    if (returning && depth) {
      Junction &j = path[depth - 1];
      const unsigned heading = (unsigned(j.taken) + 2) % 4;
      uint8_t available = 0;
      for (unsigned dir = 0; dir < 4; ++dir) {
        if (seen & (1U << dir)) available |= 1U << ((heading + dir) % 4);
      }
      // The exit just used is now behind us. Match the observed junction
      // before consuming a saved decision.
      if ((available | exitBit(j.taken)) != j.ports) return NoExit;
      const Exit next = j.remaining ? first(j.remaining) : Back;
      if (next == Back) {
        --depth;
        returning = depth != 0;
      } else {
        j.remaining &= ~exitBit(next);
        j.taken = next;
        returning = false;
      }
      return Exit((unsigned(next) + 4 - heading) % 4);
    }
    if (depth == sizeof(path) / sizeof(path[0])) return NoExit;
    const Exit next = first(seen);
    path[depth++] = {uint8_t(seen | exitBit(Back)), uint8_t(seen & ~exitBit(next)), next};
    return next;
  }

private:
  struct Junction { uint8_t ports, remaining; Exit taken; };
  static Exit first(uint8_t seen) {
    if (seen & exitBit(Forward)) return Forward;
    if (seen & exitBit(Right)) return Right;
    return Left;
  }
  Junction path[128];
  unsigned depth = 0;
  bool returning = false;
};
