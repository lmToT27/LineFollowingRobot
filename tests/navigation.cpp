// Native regression checks: c++ -std=c++17 tests/navigation.cpp -o navigation
#include "../FinishMark.h"
#include "../JunctionRoute.h"
#include <cassert>

namespace {
const uint8_t cross = exitBit(Forward) | exitBit(Left) | exitBit(Right);

void checkReturnThroughTwoJunctions() {
  JunctionRoute route;
  assert(route.choose(exitBit(Forward) | exitBit(Right)) == Forward);
  assert(route.choose(cross) == Forward);
  route.deadEnd();
  assert(route.choose(exitBit(Left)) == Left); // Forced bend on the return path.
  assert(route.choose(cross) == Left);
  route.deadEnd();
  assert(route.choose(cross) == Forward);
  route.deadEnd();
  assert(route.choose(cross) == Right); // All exits at the second node tried.
  assert(route.choose(exitBit(Forward) | exitBit(Left)) == Left);
  route.deadEnd();
  assert(route.choose(exitBit(Forward) | exitBit(Right)) == NoExit);
  assert(route.choose(exitBit(Right) | exitBit(Left)) == Left);
}

bool passMark(FinishMark &mark, MarkRun kind, unsigned samples, bool whiteAfter) {
  mark.begin(kind);
  uint32_t time = 0xfffffff8U; // Include timer wrap during the crossing.
  mark.update(false, false, time, 3);
  while (samples--) mark.update(true, false, time += 2, 3);
  for (int i = 0; i < 3; ++i) {
    if (mark.update(false, whiteAfter, time += 2, 3)) return true;
  }
  return false;
}

void checkMeasuredFinish() {
  FinishMark mark;
  assert(!passMark(mark, MarkRun::Race, 2, true));
  assert(passMark(mark, MarkRun::TeachCrossing, 8, false));
  assert(!passMark(mark, MarkRun::TeachFinish, 2, false));
  assert(!mark.ready());
  assert(passMark(mark, MarkRun::TeachFinish, 2, true));
  assert(mark.ready());
  assert(passMark(mark, MarkRun::Race, 2, true));
  assert(!passMark(mark, MarkRun::Race, 8, true));
  assert(!passMark(mark, MarkRun::Race, 2, false));
  assert(passMark(mark, MarkRun::TeachCrossing, 3, false));
  assert(!mark.ready());
  assert(!passMark(mark, MarkRun::Race, 2, true));
}
}

int main() {
  checkReturnThroughTwoJunctions();
  checkMeasuredFinish();
}
