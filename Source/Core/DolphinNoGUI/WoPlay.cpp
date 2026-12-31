// SPDX-License-Identifier: GPL-2.0-or-later
#include "DolphinNoGUI/WoPlay.h"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <windows.h>
#include <cctype>
#include <sstream>
#include "UICommon/UICommon.h"

#include "Common/FileUtil.h"
#include "Common/WoPlayPaths.h"
#include "Common/WoPlaySettings.h"
#include "Common/WoPlaySession.h"
#include "Common/StringUtil.h"
#include "Common/IniFile.h"
#include "Common/Logging/LogManager.h"
#include "Core/ActionReplay.h"
#include "Core/Config/GraphicsSettings.h"
#include "Core/Config/MainSettings.h"
#include "Core/ConfigManager.h"
#include "Core/Core.h"
#include "Core/HW/DVD/DVDInterface.h"
#include "Core/GeckoCode.h"
#include "Core/GeckoCodeConfig.h"
#include "Core/HW/GCPad.h"
#include "Core/HW/ProcessorInterface.h"
#include "Core/HW/Wiimote.h"
#include "Core/State.h"
#include "Core/System.h"
#include "VideoCommon/VideoEvents.h"

namespace WoPlay
{
namespace
{
const WoDesktop* api;
OverlayLoader overlay_loader;
std::atomic_bool presented;
Common::EventHook hook;

struct Button
{
  const char* name;
  const char* xinput;
  const char* keyboard;
  const char* gc;
  const char* wii;
};

constexpr Button buttons[] = {
    {"A", "Button A", "X", "Buttons/A", "Buttons/A"},
    {"B", "Button B", "Z", "Buttons/B", "Buttons/B"},
    {"X", "Button X", "S", "Buttons/X", "Buttons/1"},
    {"Y", "Button Y", "A", "Buttons/Y", "Buttons/2"},
    {"Plus", "Start", "RETURN", "Buttons/Start", "Buttons/+"},
    {"Minus", "Back", "BACK", "", "Buttons/-"},
    {"StickL", "Thumb L", "C", "", "Buttons/Home"},
    {"StickR", "Thumb R", "V", "", "Shake/X"},
    {"L", "Shoulder L", "Q", "Triggers/L", "Nunchuk/Buttons/C"},
    {"R", "Shoulder R", "W", "Triggers/R", "Nunchuk/Buttons/Z"},
    {"ZL", "Trigger L", "E", "Triggers/L-Analog", "Shake/Y"},
    {"ZR", "Trigger R", "D", "Buttons/Z", "Shake/Z"},
    {"Up", "Pad N", "T", "D-Pad/Up", "D-Pad/Up"},
    {"Down", "Pad S", "G", "D-Pad/Down", "D-Pad/Down"},
    {"Left", "Pad W", "F", "D-Pad/Left", "D-Pad/Left"},
    {"Right", "Pad E", "H", "D-Pad/Right", "D-Pad/Right"},
    {"LStickUp", "Left Y+", "UP", "Main Stick/Up", "Nunchuk/Stick/Up"},
    {"LStickDown", "Left Y-", "DOWN", "Main Stick/Down", "Nunchuk/Stick/Down"},
    {"LStickLeft", "Left X-", "LEFT", "Main Stick/Left", "Nunchuk/Stick/Left"},
    {"LStickRight", "Left X+", "RIGHT", "Main Stick/Right", "Nunchuk/Stick/Right"},
    {"RStickUp", "Right Y+", "I", "C-Stick/Up", "IR/Up"},
    {"RStickDown", "Right Y-", "K", "C-Stick/Down", "IR/Down"},
    {"RStickLeft", "Right X-", "J", "C-Stick/Left", "IR/Left"},
    {"RStickRight", "Right X+", "L", "C-Stick/Right", "IR/Right"},
};

std::string Input(std::string token, int player)
{
  for (const auto& b : buttons)
  {
    if (token == b.name)
      return player == 0 ? fmt::format("(`XInput/0/Gamepad:{}` | `{}`)", b.xinput, b.keyboard) :
                           fmt::format("`XInput/{}/Gamepad:{}`", player, b.xinput);
  }
  if (!token.starts_with("Key:"))
    return {};
  token.erase(0, 4);
  if (token.empty() || token.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != std::string::npos)
    return {};
  if (token.ends_with("Arrow"))
    token.resize(token.size() - 5);
  for (char& c : token)
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  static constexpr std::pair<const char*, const char*> aliases[] = {
      {"ENTER", "RETURN"}, {"BACKSPACE", "BACK"}, {"LEFTCTRL", "LCONTROL"},
      {"RIGHTCTRL", "RCONTROL"}, {"LEFTSHIFT", "LSHIFT"}, {"RIGHTSHIFT", "RSHIFT"},
      {"LEFTALT", "LMENU"}, {"RIGHTALT", "RMENU"}, {"PAGEUP", "PRIOR"}, {"PAGEDOWN", "NEXT"}};
  for (const auto& [name, key] : aliases)
    if (token == name)
      token = key;
  return "`" + token + "`";
}

std::string Expression(const std::string& binding, int player)
{
  std::istringstream alternatives(binding);
  std::string expression;
  for (std::string chord; std::getline(alternatives, chord, '|');)
  {
    std::istringstream parts(chord);
    std::string combination;
    for (std::string token; std::getline(parts, token, '+');)
    {
      const auto source = Input(token, player);
      if (source.empty())
      {
        combination.clear();
        break;
      }
      if (!combination.empty())
        combination += " & ";
      combination += source;
    }
    if (combination.empty())
      continue;
    if (!expression.empty())
      expression += " | ";
    expression += "(" + combination + ")";
  }
  return expression;
}

void Settings()
{
  UpdateMenuOptions(api->option, overlay_loader);
  Config::SetCurrent(Config::GFX_EFB_SCALE, std::clamp(std::atoi(api->option("Resolution", "1")), 1, 6));
  Config::SetCurrent(Config::GFX_SHOW_FPS, std::string_view(api->option("ShowFPS", "0")) == "1");
  const auto dir = File::GetUserPath(D_CONFIG_IDX);
  File::CreateFullPath(dir);
  for (bool wii : {false, true})
  {
    Common::IniFile ini;
    const std::string file = dir + (wii ? "WiimoteNew.ini" : "GCPadNew.ini");
    ini.Load(file);
    for (int i = 0; i < 4; ++i)
    {
      const auto mode = PortMode(api->option, wii, i);
      const auto port = std::to_string(i + 1);
      auto* pad = ini.GetOrCreateSection((wii ? "Wiimote" : "GCPad") + port);
      pad->Set("Device", std::string("DInput/0/Keyboard Mouse"));
      if (wii)
      {
        pad->Set("Source", mode == "gc" || mode == "off" ? 0 : 1);
        pad->Set("Extension", std::string(mode == "classic" ? "Classic" :
                 mode == "nunchuk" ? "Nunchuk" : "None"));
        pad->Set("Options/Sideways Wiimote", mode == "side");
      }
      for (auto& b : buttons)
      {
        const auto control = wii ? b.wii : b.gc;
        const auto key = (i ? "p" + port + "_" : "") + "Pad1/" + b.name;
        const auto expr = Expression(api->option(key.c_str(), b.name), i);
        if (*control)
          pad->Set(control, expr);
        if (wii && mode == "classic")
        {
          std::string name = b.name;
          if (name.starts_with("LStick") || name.starts_with("RStick"))
            name = name.substr(0, 1) + "-Stick/" + name.substr(6);
          else if (name == "Up" || name == "Down" || name == "Left" || name == "Right")
            name = "D-Pad/" + name;
          else if (name == "L" || name == "R")
            name = "Triggers/" + name;
          else
            name = "Buttons/" + (name == "Plus" ? "+" : name == "Minus" ? "-" : name);
          pad->Set("Classic/" + name, expr);
        }
      }
    }
    if (!ini.Save(file))
      api->log(4, "input", "Could not write the controller configuration");
  }
}

int Pause(HWND window)
{
  const auto id = SConfig::GetInstance().GetGameID();
  const auto revision = SConfig::GetInstance().GetRevision();
  const auto path = File::GetUserPath(D_GAMESETTINGS_IDX) + id + ".ini";
  Common::IniFile local;
  local.Load(path);
  const auto defaults = SConfig::LoadDefaultGameIni(id, revision);
  auto ar = ActionReplay::LoadCodes(defaults, local);
  auto gecko = Gecko::LoadCodes(defaults, local);
  const bool enabled = Config::Get(Config::MAIN_ENABLE_CHEATS);
  std::vector<WoDolphinCheat> codes;
  for (const auto& code : ar)
    codes.push_back({code.name.c_str(), code.enabled});
  for (const auto& code : gecko)
    codes.push_back({code.name.c_str(), code.enabled});
  unsigned occupied = 0;
  for (int i = 1; i <= 10; ++i)
    if (State::GetUnixTimeOfSlot(i))
      occupied |= 1u << (i - 1);
  const int cmd = api->menu(window, id.c_str(), occupied, current_disc, codes.data(),
                            static_cast<unsigned>(codes.size()));
  size_t index = 0;
  bool changed = false;
  const auto apply = [&](auto& list) {
    for (auto& code : list)
    {
      changed |= code.enabled != codes[index].enabled;
      code.enabled = codes[index++].enabled;
    }
  };
  apply(ar);
  apply(gecko);
  if (changed && !id.empty())
  {
    File::CreateFullPath(File::GetUserPath(D_GAMESETTINGS_IDX));
    ActionReplay::SaveCodes(&local, ar);
    Gecko::SaveCodes(local, gecko);
    if (!local.Save(path))
      api->log(4, "cheats", "Could not save game codes");
  }
  const bool requested = std::string_view(api->option("MAIN_ENABLE_CHEATS", "0")) == "1";
  if (enabled != requested || (changed && enabled))
  {
    Config::SetCurrent(Config::MAIN_ENABLE_CHEATS, true);
    if (requested)
    {
      ActionReplay::ApplyCodes(ar, id, revision);
      Gecko::SetActiveCodes(gecko, id, revision);
    }
    else
    {
      ActionReplay::ApplyCodes({}, id, revision);
      Gecko::SetActiveCodes({}, id, revision);
      Config::SetCurrent(Config::MAIN_ENABLE_CHEATS, false);
    }
  }
  Settings();
  Pad::LoadConfig();
  Wiimote::LoadConfig();
  SetForegroundWindow(window);
  return cmd;
}
}  // namespace

bool Open(std::vector<std::string>& args)
{
  if (args.size() != 1 || !_wgetenv(L"WOPLAY_DATA_ROOT"))
    return true;
  const auto path = std::filesystem::path(UTF8ToWString(File::GetExeDirectory())) / L"woplay_dolphin.dll";
  HMODULE dll = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
                                                     LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!dll)
    return false;
  using OpenFunction = const WoDesktop* (*)();
  auto open = reinterpret_cast<OpenFunction>(GetProcAddress(dll, "wo_dolphin_open_v4"));
  if (!open || !(api = open()))
    return false;
  // Older v4 bridges only support the built-in PNG fallback.
  overlay_loader.load = reinterpret_cast<decltype(overlay_loader.load)>(
      GetProcAddress(dll, "wo_dolphin_load_overlay"));
  overlay_loader.release = reinterpret_cast<decltype(overlay_loader.release)>(
      GetProcAddress(dll, "wo_dolphin_free_overlay"));
  InitDiscs(api->rom(), api->disc);
  args.insert(args.end(), {"-p", "win32", "-u", api->user(), "-e", api->rom()});
  return true;
}

void Paths()
{
  if (!api)
    return;
  cheat_directory = api->cheats();
  File::SetUserPath(D_SCREENSHOTS_IDX, api->screenshots());
  SetPaths(api->platform(), api->save(), api->states(), api->platform_save(), api->bios(),
           api->imported() != 0);
}

void Configure()
{
  if (!api)
    return;
  ConfigureSession(api->option, std::string_view(api->platform()) == "wii");
  UICommon::CreateDirectories();
  Settings();
  hook = GetVideoEvents().after_present_event.Register([](const PresentInfo&) { presented = true; });
  if (api->logging(4))
  {
    using namespace Common::Log;
    struct Listener final : LogListener
    {
      void Log(LogLevel level, const char* message) override
      {
        api->log(level == LogLevel::LERROR ? 4 : level == LogLevel::LWARNING ? 3 :
                 level == LogLevel::LDEBUG ? 1 : 2, "dolphin", message);
      }
    };
    auto* logs = LogManager::GetInstance();
    logs->RegisterListener(LogListener::LOG_WINDOW_LISTENER, std::make_unique<Listener>());
    logs->EnableListener(LogListener::LOG_WINDOW_LISTENER, true);
    logs->SetConfigLogLevel(api->logging(1) ? LogLevel::LDEBUG :
                            api->logging(2) ? LogLevel::LINFO : LogLevel::LWARNING);
    for (int i = 0; i < static_cast<int>(LogType::NUMBER_OF_LOGS); ++i)
      logs->SetEnable(static_cast<LogType>(i), true);
  }
}

static void LoadFromMenu(Core::System& system, int slot)
{
  if (!LoadSlot(system, slot))
    Core::DisplayMessage("Cannot open the disc required by this state", 4000);
}

bool Update(void* hwnd, bool menu)
{
  if (!api)
    return false;
  auto& sys = Core::System::GetInstance();
  if (Core::GetState(sys) != Core::State::Running)
    return false;
  if (presented.exchange(false))
  {
    api->loaded();
    api->frame(1);
  }
  const auto keys = GetForegroundWindow() == hwnd ? api->shortcuts() : 0;
  if (keys & 2)
    Save(sys, 1);
  if ((keys & 4) && State::GetUnixTimeOfSlot(1))
    LoadFromMenu(sys, 1);
  if (!menu && !(keys & 1))
    return false;
  Core::SetState(sys, Core::State::Paused);
  api->frame(0);
  const int cmd = Pause(static_cast<HWND>(hwnd));
  if (cmd == 2)
    return true;
  if (cmd >= 100)
  {
    if (const auto* disc = api->disc(cmd - 100))
    {
      sys.GetDVDInterface().ChangeDisc(Core::CPUThreadGuard{sys}, std::string(disc));
      current_disc = cmd - 100;
    }
  }
  if (cmd == 3)
    sys.GetProcessorInterface().ResetButton_Tap();
  if (cmd > 20 && cmd <= 30)
    Save(sys, cmd - 20);
  if (cmd > 40 && cmd <= 50)
    LoadFromMenu(sys, cmd - 40);
  Core::SetState(sys, Core::State::Running);
  return false;
}

void Close(int result)
{
  if (api)
  {
    hook.reset();
    api->finish(result ? "Dolphin could not start the game" : nullptr);
  }
}
}  // namespace WoPlay
