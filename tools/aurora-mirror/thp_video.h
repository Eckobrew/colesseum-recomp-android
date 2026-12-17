#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

struct ThpVideoFrame {
  unsigned width=0,height=0;
  std::vector<uint8_t> y,u,v; // GameCube I8 texture tiles, 8 pixels by 4 rows.
};
// Decode to temporary planes. Failure leaves the caller's frame untouched.
bool decode_thp_video(std::span<const uint8_t> source, ThpVideoFrame& frame);
// Validate the known SDK player's 1-/2-component frame wrapper and destination
// ranges, then commit all three planes. Decline without modifying RAM on error.
bool decode_guest_thp_video(std::span<uint8_t> ram, uint32_t input,
                            uint32_t y,uint32_t u,uint32_t v);
