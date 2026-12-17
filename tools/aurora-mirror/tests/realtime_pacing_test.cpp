#include "realtime_pacing.h"
#include <stdexcept>
int main() {
  using namespace std::chrono;
  using Time = steady_clock::time_point;
  auto check=[](bool ok){if(!ok) throw std::runtime_error("real-time pacing regression");};
  Time due{seconds(10)};
  check(rebase_late_field(due-milliseconds(3),due)==due);
  check(rebase_late_field(due+milliseconds(2),due)==due);
  auto now=due+seconds(3);
  auto rebased=rebase_late_field(now,due);
  check(rebased==now); // Shader/IO stall is not replayed as a speed burst.
  auto next=rebased+nanoseconds(1001000000ull/60ull);
  check(rebase_late_field(now+milliseconds(2),next)==next);
  check(next>now+milliseconds(16)); // Next field must still wait normally.
}
