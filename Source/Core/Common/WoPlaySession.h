// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string_view>
#include <picojson.h>
#include "Common/WoPlayDisplay.h"
#include "Common/FileUtil.h"
#include "Common/WoPlaySettings.h"
#include "Core/ConfigManager.h"
#include "Core/Core.h"
#include "Core/HW/DVD/DVDInterface.h"
#include "Core/State.h"
#include "Core/System.h"
#include "DiscIO/VolumeDisc.h"
#include "../../../../GBAStationEX/woplay-sdk/tools/cores/native/dolphin_disc.hpp"
#include "VideoCommon/FrameDumper.h"

namespace WoPlay
{
inline void UpdateMenuOptions(Option option, OverlayLoader loader)
{
  auto view = std::make_shared<Display>();
  if (std::string_view(option("overlayEnabled", "false")) == "true")
  {
    view->overlay = option("overlayPath", "");
    view->loader = loader;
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

inline unsigned current_disc = 0;
inline std::string launch_image;
inline dolphin_slots::DiscPath disc_path = nullptr;

inline void InitDiscs(const char* rom, dolphin_slots::DiscPath paths)
{
  launch_image = rom;
  disc_path = paths;
  const int index = dolphin_slots::resolve(rom, paths);
  current_disc = index < 0 ? 0 : static_cast<unsigned>(index);
}

inline std::string SlotPath(int slot)
{
  return File::GetUserPath(D_STATESAVES_IDX) + SConfig::GetInstance().GetGameID() +
         (slot < 10 ? ".s0" : ".s") + std::to_string(slot);
}

inline bool HasDisc(Core::System& system)
{
  Core::CPUThreadGuard guard{system};
  return system.GetDVDInterface().IsDiscInside();
}

inline bool Save(Core::System& system, int slot)
{
  const bool multiple = disc_path(1) != nullptr;
  if (multiple && !HasDisc(system))
  {
    Core::DisplayMessage("Wait for disc insertion before saving", 3000);
    return false;
  }

  // Capture the selection now, not when the asynchronous writer finishes.
  const std::string image = multiple ? disc_path(current_disc) : "";
  State::SaveWithCallback(system, slot, [image](const std::string& file) {
    const auto metadata = file + ".disc";
    if (image.empty())
    {
      if (File::Exists(metadata))
        File::Delete(metadata);
    }
    else if (!File::WriteStringToFile(metadata, image))
    {
      File::Delete(metadata);
      Core::DisplayMessage("Disc information could not be saved", 3000);
    }
  });
  if (g_frame_dumper)
    g_frame_dumper->SaveScreenshot(SlotPath(slot) + ".png");
  return true;
}

// Dolphin restores drive state but keeps the host image open. A normal ChangeDisc
// schedules insertion one second later, so mount the saved image before loading.
inline bool LoadSlot(Core::System& system, int slot, void (*track)(int) = nullptr)
{
  const int index = dolphin_slots::stateDisc(SlotPath(slot), disc_path, launch_image.c_str());
  if (index == dolphin_slots::missing)
    return false;

  std::unique_ptr<DiscIO::VolumeDisc> image;
  if (index >= 0 && disc_path(1) &&
      (static_cast<unsigned>(index) != current_disc || !HasDisc(system)))
  {
    image = DiscIO::CreateDiscForCore(disc_path(index));
    if (!image)
      return false;
    current_disc = static_cast<unsigned>(index);
  }

  if (track)
    track(slot);
  if (image)
  {
    // Keep mounting and loading in one CPU job, including unpaused hotkey loads.
    Core::RunOnCPUThread(system, [&system, slot, image = std::move(image)]() mutable {
      system.GetDVDInterface().SetDisc(std::move(image), std::nullopt);
      State::Load(system, slot);
    });
  }
  else
  {
    State::Load(system, slot);
  }
  return true;
}
}  // namespace WoPlay
