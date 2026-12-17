#pragma once
#include <algorithm>
#include <cstdint>

// Wait for real queued GPU work while keeping the platform event loop responsive.
// Callbacks make cancellation and changing queue sizes testable without a GPU.
template <class Pending, class Pump, class Progress, class Wait>
bool prepare_graphics_cache(Pending pending, Pump pump, Progress progress, Wait wait) {
  uint32_t remaining = pending();
  uint32_t total = remaining;
  for (;;) {
    if (!pump()) return false;
    progress(total - remaining, total);
    if (remaining == 0) return true;
    wait();
    remaining = pending();
    total = std::max(total, remaining);
  }
}
