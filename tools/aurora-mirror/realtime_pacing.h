#pragma once
#include <chrono>

// A stall must not become seconds of faster-than-real-time simulation. Keep
// ordinary sub-field scheduling jitter, but discard accumulated wall-clock debt.
template<class TimePoint>
TimePoint rebase_late_field(TimePoint now, TimePoint due) {
  constexpr auto field = std::chrono::nanoseconds(1001000000ull / 60ull);
  return now - due > field ? now : due;
}
