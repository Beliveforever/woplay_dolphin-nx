// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string_view>

namespace WoPlay
{
// Dolphin's InternalResolution is an integer. Reserve a session-only value
// outside the native range (0 = auto, positive values = integral scales).
inline constexpr int SCALE_3_OVER_2 = -3;

constexpr int ParseResolution(std::string_view value)
{
  if (value == "1.5")
    return SCALE_3_OVER_2;
  if (value.size() == 1 && value.front() >= '1' && value.front() <= '6')
    return value.front() - '0';
  return 1;
}
}  // namespace WoPlay
