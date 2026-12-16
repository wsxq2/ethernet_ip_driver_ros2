#pragma once

#include <cstdint>

namespace eipScanner
{
// Preserve phase but emit at most one packet per poll.
inline bool sendDue(uint32_t & remainder, uint64_t elapsed, uint32_t period)
{
  if (period == 0) {
    remainder = 0;
    return false;
  }
  const uint64_t total = remainder + elapsed;
  remainder = total % period;
  return total >= period;
}
}  // namespace eipScanner
