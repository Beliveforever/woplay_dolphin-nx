// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <chrono>
#include <string_view>
#include <picojson.h>
#include "Common/WoPlayDisplay.h"
#include "Common/FileUtil.h"
#include "Common/WoPlaySettings.h"
#include "Core/ConfigManager.h"
#include "Core/State.h"
#include "VideoCommon/FrameDumper.h"

namespace WoPlay
{
inline int cycle_interval = 0;
inline bool save_on_exit = false;
inline auto cycle_start = std::chrono::steady_clock::now();

inline void UpdateMenuOptions(Option option)
{
  const int minutes = std::atoi(option("CycleMinutes", "0"));
  if (cycle_interval != minutes)
    cycle_start = std::chrono::steady_clock::now();
  cycle_interval = minutes;
  save_on_exit = std::string_view(option("save_on_exit", "false")) == "true";
  auto view = std::make_shared<Display>();
  if (std::string_view(option("overlayEnabled", "false")) == "true")
  {
    view->overlay = option("overlayPath", "");
    view->above = std::string_view(option("overlayLayer", "above")) == "above";
  }
  if (std::string_view(option("GFX_ASPECT_RATIO", "0")) == "custom")
  {
    view->x = 0.125f;
    view->width = 0.75f;
    view->height = 1;
    picojson::value data;
    const std::string text = option("WoPlay/CustomFrame", "");
    if (picojson::parse(data, text).empty() && data.is<picojson::object>())
    {
      const auto number = [&](const char* key) {
        const auto& value = data.get(key);
        return value.is<double>() ? static_cast<float>(value.get<double>()) : -1.f;
      };
      const float x = number("x"), y = number("y"), w = number("width"), h = number("height");
      if (x >= 0 && y >= 0 && w >= .01f && h >= .01f && x + w <= 1.00001f && y + h <= 1.00001f)
      {
        view->x = x;
        view->y = y;
        view->width = w;
        view->height = h;
      }
    }
  }
  display.store(std::move(view));
}

inline void SaveOnExit(Core::System& system)
{
  if (!save_on_exit)
    return;
  State::Save(system, 11);
  // The state writer owns the slot lock until the file is closed.
  State::GetUnixTimeOfSlot(11);
}

inline void Save(Core::System& system, int slot)
{
  State::Save(system, slot);
  if (g_frame_dumper)
    g_frame_dumper->SaveScreenshot(File::GetUserPath(D_STATESAVES_IDX) +
        SConfig::GetInstance().GetGameID() + (slot < 10 ? ".s0" : ".s") +
        std::to_string(slot) + ".png");
}

inline int Cycle(Core::System& system)
{
  using Clock = std::chrono::steady_clock;
  static int slot = 12;
  if (cycle_interval <= 0 || Clock::now() - cycle_start < std::chrono::minutes(cycle_interval))
    return 0;
  cycle_start = Clock::now();
  const int current = slot;
  slot = slot == 14 ? 12 : slot + 1;
  Save(system, current);
  return current;
}
}  // namespace WoPlay
