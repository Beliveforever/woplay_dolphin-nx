// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdlib>
#include <string>
#include <string_view>
#include <type_traits>

#include "Common/Config/Config.h"
#include "Common/WoPlayResolution.h"
#include "Core/Config/GraphicsSettings.h"
#include "Core/Config/MainSettings.h"
#include "Core/Config/WiimoteSettings.h"
#include "Core/HW/SI/SI_Device.h"
#include "Core/HW/Wiimote.h"
#include "Core/PowerPC/PowerPC.h"
#include "Core/Config/SYSCONFSettings.h"

namespace WoPlay
{
using Option = const char* (*)(const char*, const char*);

// Apply the selected values to this run only. Keep the native INIs intact.
template <typename T>
inline void Apply(Option option, const char* key, const Config::Info<T>& setting)
{
  const char* value = option(key, "");
  if (!*value && key != std::string_view("GFX_ENHANCE_POST_SHADER"))
    return;
  if constexpr (std::is_same_v<T, std::string>)
    Config::SetCurrent(setting, std::string(value));
  else if constexpr (std::is_floating_point_v<T>)
    Config::SetCurrent(setting, static_cast<T>(std::strtod(value, nullptr)));
  else
    Config::SetCurrent(setting, static_cast<T>(std::strtoll(value, nullptr, 10)));
}

inline std::string_view PortMode(Option option, bool wii, int player)
{
  const auto key = std::string(wii ? "WiiPort" : "GCPort") + std::to_string(player + 1);
  return option(key.c_str(), player ? "off" : wii ? "nunchuk" : "gc");
}

inline void ConfigureSession(Option option, bool wii)
{
  Config::ConfigChangeCallbackGuard guard;
  Config::SetCurrent(Config::MAIN_GFX_BACKEND, std::string("Vulkan"));
  for (int i = 0; i < 4; ++i)
  {
    const auto mode = PortMode(option, wii, i);
    Config::SetCurrent(Config::GetInfoForSIDevice(i), mode == "gc" ?
                           SerialInterface::SIDEVICE_GC_CONTROLLER : SerialInterface::SIDEVICE_NONE);
    if (wii)
      Config::SetCurrent(Config::GetInfoForWiimoteSource(i), mode == "gc" || mode == "off" ?
                             WiimoteSource::None : WiimoteSource::Emulated);
  }
  Config::SetCurrent(Config::GFX_EFB_SCALE, ParseResolution(option("Resolution", "1")));
  Apply(option, "ShowFPS", Config::GFX_SHOW_FPS);
  Apply(option, "GFX_ASPECT_RATIO", Config::GFX_ASPECT_RATIO);
  Apply(option, "GFX_VSYNC", Config::GFX_VSYNC);
  Apply(option, "GFX_WIDESCREEN_HACK", Config::GFX_WIDESCREEN_HACK);
  Apply(option, "GFX_CROP_TO_ASPECT_RATIO", Config::GFX_CROP_TO_ASPECT_RATIO);
  Apply(option, "GFX_ENHANCE_OUTPUT_RESAMPLING", Config::GFX_ENHANCE_OUTPUT_RESAMPLING);
  Apply(option, "GFX_ENHANCE_POST_SHADER", Config::GFX_ENHANCE_POST_SHADER);
  Apply(option, "GFX_MSAA", Config::GFX_MSAA);
  Apply(option, "GFX_SSAA", Config::GFX_SSAA);
  Apply(option, "GFX_ENHANCE_MAX_ANISOTROPY", Config::GFX_ENHANCE_MAX_ANISOTROPY);
  Apply(option, "GFX_ENHANCE_FORCE_TEXTURE_FILTERING", Config::GFX_ENHANCE_FORCE_TEXTURE_FILTERING);
  Apply(option, "GFX_ENABLE_PIXEL_LIGHTING", Config::GFX_ENABLE_PIXEL_LIGHTING);
  Apply(option, "GFX_DISABLE_FOG", Config::GFX_DISABLE_FOG);
  Apply(option, "GFX_ENHANCE_FORCE_TRUE_COLOR", Config::GFX_ENHANCE_FORCE_TRUE_COLOR);
  Apply(option, "GFX_ENHANCE_DISABLE_COPY_FILTER", Config::GFX_ENHANCE_DISABLE_COPY_FILTER);
  Apply(option, "GFX_ENHANCE_ARBITRARY_MIPMAP_DETECTION", Config::GFX_ENHANCE_ARBITRARY_MIPMAP_DETECTION);
  Apply(option, "GFX_HACK_VERTEX_ROUNDING", Config::GFX_HACK_VERTEX_ROUNDING);
  Apply(option, "GFX_HIRES_TEXTURES", Config::GFX_HIRES_TEXTURES);
  Apply(option, "GFX_CACHE_HIRES_TEXTURES", Config::GFX_CACHE_HIRES_TEXTURES);
  Apply(option, "GFX_MODS_ENABLE", Config::GFX_MODS_ENABLE);
  Apply(option, "GFX_SHADER_COMPILATION_MODE", Config::GFX_SHADER_COMPILATION_MODE);
  Apply(option, "GFX_SAFE_TEXTURE_CACHE_COLOR_SAMPLES", Config::GFX_SAFE_TEXTURE_CACHE_COLOR_SAMPLES);
  Apply(option, "GFX_WAIT_FOR_SHADERS_BEFORE_STARTING", Config::GFX_WAIT_FOR_SHADERS_BEFORE_STARTING);
  Apply(option, "GFX_SHADER_CACHE", Config::GFX_SHADER_CACHE);
  Apply(option, "GFX_SAVE_TEXTURE_CACHE_TO_STATE", Config::GFX_SAVE_TEXTURE_CACHE_TO_STATE);
  Apply(option, "GFX_ENABLE_GPU_TEXTURE_DECODING", Config::GFX_ENABLE_GPU_TEXTURE_DECODING);
  Apply(option, "GFX_HACK_FAST_TEXTURE_SAMPLING", Config::GFX_HACK_FAST_TEXTURE_SAMPLING);
  Apply(option, "GFX_FAST_DEPTH_CALC", Config::GFX_FAST_DEPTH_CALC);
  Apply(option, "GFX_HACK_BBOX_ENABLE", Config::GFX_HACK_BBOX_ENABLE);
  Apply(option, "GFX_HACK_VI_SKIP", Config::GFX_HACK_VI_SKIP);
  Apply(option, "GFX_HACK_EFB_ACCESS_ENABLE", Config::GFX_HACK_EFB_ACCESS_ENABLE);
  Apply(option, "GFX_HACK_EFB_DEFER_INVALIDATION", Config::GFX_HACK_EFB_DEFER_INVALIDATION);
  Apply(option, "GFX_HACK_EFB_EMULATE_FORMAT_CHANGES", Config::GFX_HACK_EFB_EMULATE_FORMAT_CHANGES);
  Apply(option, "GFX_HACK_COPY_EFB_SCALED", Config::GFX_HACK_COPY_EFB_SCALED);
  Apply(option, "GFX_HACK_SKIP_EFB_COPY_TO_RAM", Config::GFX_HACK_SKIP_EFB_COPY_TO_RAM);
  Apply(option, "GFX_HACK_DEFER_EFB_COPIES", Config::GFX_HACK_DEFER_EFB_COPIES);
  Apply(option, "GFX_HACK_SKIP_XFB_COPY_TO_RAM", Config::GFX_HACK_SKIP_XFB_COPY_TO_RAM);
  Apply(option, "GFX_HACK_IMMEDIATE_XFB", Config::GFX_HACK_IMMEDIATE_XFB);
  Apply(option, "GFX_HACK_SKIP_DUPLICATE_XFBS", Config::GFX_HACK_SKIP_DUPLICATE_XFBS);
  Apply(option, "GFX_CC_CORRECT_COLOR_SPACE", Config::GFX_CC_CORRECT_COLOR_SPACE);
  Apply(option, "GFX_CC_GAME_COLOR_SPACE", Config::GFX_CC_GAME_COLOR_SPACE);
  Apply(option, "GFX_CC_CORRECT_GAMMA", Config::GFX_CC_CORRECT_GAMMA);
  Apply(option, "GFX_CC_GAME_GAMMA", Config::GFX_CC_GAME_GAMMA);
  Apply(option, "GFX_CC_SDR_DISPLAY_GAMMA_SRGB", Config::GFX_CC_SDR_DISPLAY_GAMMA_SRGB);
  Apply(option, "GFX_CC_SDR_DISPLAY_CUSTOM_GAMMA", Config::GFX_CC_SDR_DISPLAY_CUSTOM_GAMMA);
  Apply(option, "GFX_ENHANCE_HDR_OUTPUT", Config::GFX_ENHANCE_HDR_OUTPUT);
  Apply(option, "GFX_CC_HDR_PAPER_WHITE_NITS", Config::GFX_CC_HDR_PAPER_WHITE_NITS);
  Apply(option, "GFX_STEREO_MODE", Config::GFX_STEREO_MODE);
  Apply(option, "GFX_STEREO_DEPTH", Config::GFX_STEREO_DEPTH);
  Apply(option, "GFX_STEREO_CONVERGENCE", Config::GFX_STEREO_CONVERGENCE);
  Apply(option, "GFX_STEREO_SWAP_EYES", Config::GFX_STEREO_SWAP_EYES);
  Apply(option, "GFX_STEREO_PER_EYE_RESOLUTION_FULL", Config::GFX_STEREO_PER_EYE_RESOLUTION_FULL);
#ifdef __SWITCH__
  Apply(option, "LSFG", Config::GFX_LSFG_ENABLED);
  Apply(option, "GFX_LSFG_MODE", Config::GFX_LSFG_MODE);
  Apply(option, "GFX_LSFG_MULTIPLIER", Config::GFX_LSFG_MULTIPLIER);
  Apply(option, "GFX_LSFG_TARGET_FPS", Config::GFX_LSFG_TARGET_FPS);
  Apply(option, "GFX_LSFG_FLOW_SCALE", Config::GFX_LSFG_FLOW_SCALE);
  Apply(option, "GFX_LSFG_PERFORMANCE_MODE", Config::GFX_LSFG_PERFORMANCE_MODE);
  Apply(option, "GFX_MAKO_SCALER", Config::GFX_MAKO_SCALER);
  Apply(option, "GFX_MAKO_SHARPNESS", Config::GFX_MAKO_SHARPNESS);
  Apply(option, "GFX_MAKO_SMAA", Config::GFX_MAKO_SMAA);
  Apply(option, "MAIN_SWITCH_GBA_SCREENS", Config::MAIN_SWITCH_GBA_SCREENS);
  Apply(option, "MAIN_SWITCH_GBA_SCREEN_CORNER", Config::MAIN_SWITCH_GBA_SCREEN_CORNER);
  Apply(option, "MAIN_EMULATE_SKYLANDER_PORTAL", Config::MAIN_EMULATE_SKYLANDER_PORTAL);
  Apply(option, "MAIN_SKYLANDERS_PATH", Config::MAIN_SKYLANDERS_PATH);
#ifdef HAS_LIBMGBA
  Apply(option, "MAIN_GBA_BIOS_PATH", Config::MAIN_GBA_BIOS_PATH);
  Apply(option, "MAIN_GBA_SAVES_IN_ROM_PATH", Config::MAIN_GBA_SAVES_IN_ROM_PATH);
  for (int i = 0; i < 4; ++i)
  {
    const auto key = "GBA_ROM_" + std::to_string(i + 1);
    Apply(option, key.c_str(), Config::MAIN_GBA_ROM_PATHS[i]);
  }
#endif
  Apply(option, "MAIN_SWITCH_TOUCHSCREEN_POINTER", Config::MAIN_SWITCH_TOUCHSCREEN_POINTER);
  Apply(option, "MAIN_SWITCH_TOUCHSCREEN_CLICK", Config::MAIN_SWITCH_TOUCHSCREEN_CLICK);
#endif
  if (std::string_view(option("MAIN_CPU_CORE", "jit")) == "jit")
    Config::SetCurrent(Config::MAIN_CPU_CORE, PowerPC::DefaultCPUCore());
  else
    Apply(option, "MAIN_CPU_CORE", Config::MAIN_CPU_CORE);
  Apply(option, "MAIN_EMULATION_SPEED", Config::MAIN_EMULATION_SPEED);
  Apply(option, "MAIN_ENABLE_CHEATS", Config::MAIN_ENABLE_CHEATS);
  Apply(option, "MAIN_CPU_THREAD", Config::MAIN_CPU_THREAD);
  Apply(option, "MAIN_FAST_DISC_SPEED", Config::MAIN_FAST_DISC_SPEED);
  Apply(option, "MAIN_MMU", Config::MAIN_MMU);
  Apply(option, "MAIN_ACCURATE_CPU_CACHE", Config::MAIN_ACCURATE_CPU_CACHE);
  Apply(option, "MAIN_CORRECT_TIME_DRIFT", Config::MAIN_CORRECT_TIME_DRIFT);
  Apply(option, "MAIN_PRECISION_FRAME_TIMING", Config::MAIN_PRECISION_FRAME_TIMING);
  Apply(option, "MAIN_RUSH_FRAME_PRESENTATION", Config::MAIN_RUSH_FRAME_PRESENTATION);
  Apply(option, "MAIN_SMOOTH_EARLY_PRESENTATION", Config::MAIN_SMOOTH_EARLY_PRESENTATION);
  Apply(option, "MAIN_OVERCLOCK_ENABLE", Config::MAIN_OVERCLOCK_ENABLE);
  Apply(option, "MAIN_OVERCLOCK", Config::MAIN_OVERCLOCK);
  Apply(option, "MAIN_VI_OVERCLOCK_ENABLE", Config::MAIN_VI_OVERCLOCK_ENABLE);
  Apply(option, "MAIN_VI_OVERCLOCK", Config::MAIN_VI_OVERCLOCK);
  Apply(option, "MAIN_AUDIO_VOLUME", Config::MAIN_AUDIO_VOLUME);
  Apply(option, "MAIN_DSP_HLE", Config::MAIN_DSP_HLE);
  Apply(option, "MAIN_AUDIO_LATENCY", Config::MAIN_AUDIO_LATENCY);
  Apply(option, "MAIN_AUDIO_BUFFER_SIZE", Config::MAIN_AUDIO_BUFFER_SIZE);
  Apply(option, "MAIN_AUDIO_FILL_GAPS", Config::MAIN_AUDIO_FILL_GAPS);
  Apply(option, "MAIN_AUDIO_PRESERVE_PITCH", Config::MAIN_AUDIO_PRESERVE_PITCH);
  Apply(option, "MAIN_AUDIO_MUTE_ON_DISABLED_SPEED_LIMIT", Config::MAIN_AUDIO_MUTE_ON_DISABLED_SPEED_LIMIT);
  Apply(option, "MAIN_SERIAL_PORT_1", Config::MAIN_SERIAL_PORT_1);
  Apply(option, "MAIN_BBA_BUILTIN_DNS", Config::MAIN_BBA_BUILTIN_DNS);
  Apply(option, "MAIN_BBA_BUILTIN_IP", Config::MAIN_BBA_BUILTIN_IP);
  Apply(option, "MAIN_BBA_XLINK_IP", Config::MAIN_BBA_XLINK_IP);
  Apply(option, "MAIN_BBA_XLINK_CHAT_OSD", Config::MAIN_BBA_XLINK_CHAT_OSD);
  Apply(option, "MAIN_BBA_TAPSERVER_DESTINATION", Config::MAIN_BBA_TAPSERVER_DESTINATION);
  Apply(option, "MAIN_MODEM_TAPSERVER_DESTINATION", Config::MAIN_MODEM_TAPSERVER_DESTINATION);
  Apply(option, "MAIN_GC_LANGUAGE", Config::MAIN_GC_LANGUAGE);
  Apply(option, "MAIN_SKIP_IPL", Config::MAIN_SKIP_IPL);
  Apply(option, "MAIN_SLOT_A", Config::MAIN_SLOT_A);
  Apply(option, "MAIN_SLOT_B", Config::MAIN_SLOT_B);
  Apply(option, "SYSCONF_LANGUAGE", Config::SYSCONF_LANGUAGE);
  Apply(option, "SYSCONF_SOUND_MODE", Config::SYSCONF_SOUND_MODE);
  Apply(option, "SYSCONF_WIDESCREEN", Config::SYSCONF_WIDESCREEN);
  Apply(option, "SYSCONF_PROGRESSIVE_SCAN", Config::SYSCONF_PROGRESSIVE_SCAN);
  Apply(option, "SYSCONF_PAL60", Config::SYSCONF_PAL60);
  Apply(option, "SYSCONF_SCREENSAVER", Config::SYSCONF_SCREENSAVER);
  Apply(option, "MAIN_WII_WIILINK_ENABLE", Config::MAIN_WII_WIILINK_ENABLE);
  Apply(option, "SYSCONF_SENSOR_BAR_POSITION", Config::SYSCONF_SENSOR_BAR_POSITION);
  Apply(option, "SYSCONF_SENSOR_BAR_SENSITIVITY", Config::SYSCONF_SENSOR_BAR_SENSITIVITY);
  Apply(option, "SYSCONF_WIIMOTE_MOTOR", Config::SYSCONF_WIIMOTE_MOTOR);
  Apply(option, "MAIN_WIIMOTE_ENABLE_SPEAKER", Config::MAIN_WIIMOTE_ENABLE_SPEAKER);
  Apply(option, "SYSCONF_SPEAKER_VOLUME", Config::SYSCONF_SPEAKER_VOLUME);
  Apply(option, "MAIN_WII_SD_CARD", Config::MAIN_WII_SD_CARD);
  Apply(option, "MAIN_ALLOW_SD_WRITES", Config::MAIN_ALLOW_SD_WRITES);
  Apply(option, "MAIN_WII_SD_CARD_ENABLE_FOLDER_SYNC", Config::MAIN_WII_SD_CARD_ENABLE_FOLDER_SYNC);
  Apply(option, "MAIN_WII_SD_CARD_FILESIZE", Config::MAIN_WII_SD_CARD_FILESIZE);
}
}  // namespace WoPlay
