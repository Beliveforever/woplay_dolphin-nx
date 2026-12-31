// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <memory>
#include <string>

namespace WoPlay
{
struct OverlayLoader
{
  unsigned char* (*load)(const char*, int*, int*) = nullptr;
  void (*release)(void*) = nullptr;
};

struct Display
{
  float x = 0, y = 0, width = 0, height = 0;
  std::string overlay;
  OverlayLoader loader;
  bool above = true;
};

// Publish a complete snapshot only when settings change. GPU resources stay on the video thread.
inline std::atomic<std::shared_ptr<const Display>> display;
}  // namespace WoPlay
