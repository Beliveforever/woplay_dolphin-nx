// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <string_view>

#include "Common/CommonPaths.h"
#include "Common/FileUtil.h"

namespace WoPlay
{
// Set once before UICommon::Init, including its crash recovery and config callbacks.
inline bool session_paths = false;
inline std::string gc_bios;
inline std::string cheat_directory;

inline void SetPaths(std::string_view platform, const std::string& save, const std::string& states,
                     const std::string& player, const std::string& bios, bool imported)
{
  session_paths = true;
  File::SetUserPath(D_STATESAVES_IDX, states);
  if (platform == "gamecube")
  {
    gc_bios = bios;
    File::SetUserPath(D_GCUSER_IDX, save + "/GC");
    File::CreateFullPath(File::GetUserPath(D_GCUSER_IDX));
    // Dolphin initializes Wii settings even during a GameCube boot. Leave those in User.
    return;
  }

  const std::string legacy = save + "/Wii";
  const std::string nand = imported || File::IsDirectory(legacy) ? legacy : player + "/NAND";
  File::SetUserPath(D_WIIROOT_IDX, nand);
  File::SetUserPath(D_WIISYSCONF_IDX, nand + "/" WII_SYSCONF_DIR);
  File::SetUserPath(F_WIISYSCONF_IDX, File::GetUserPath(D_WIISYSCONF_IDX) + WII_SYSCONF);
  File::CreateFullPath(File::GetUserPath(D_WIISYSCONF_IDX));

  const std::string image = player + "/" WII_SD_CARD_IMAGE;
  // Keep an existing global image and its sync directory together until the player supplies one.
  if (File::Exists(image) || !File::Exists(File::GetUserPath(F_WIISDCARDIMAGE_IDX)))
  {
    File::SetUserPath(F_WIISDCARDIMAGE_IDX, image);
    File::SetUserPath(D_WIISDCARDSYNCFOLDER_IDX, player + "/" WIISDSYNC_DIR);
  }
}

inline std::string SharedIPL(const std::string& region)
{
  if (gc_bios.empty())
    return {};
  const auto file = gc_bios + "/" + region + "/" GC_IPL;
  return File::Exists(file) ? file : std::string{};
}
}  // namespace WoPlay
