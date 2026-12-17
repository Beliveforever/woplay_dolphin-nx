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
#include "Common/StringUtil.h"
#include "Common/IniFile.h"
#include "Common/Logging/LogManager.h"
#include "Core/ActionReplay.h"
#include "Core/Config/GraphicsSettings.h"
#include "Core/Config/MainSettings.h"
#include "Core/ConfigManager.h"
#include "Core/Core.h"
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

std::string Input(std::string token)
{
  for (const auto& b : buttons)
  {
    if (token == b.name)
      return fmt::format("(`XInput/0/Gamepad:{}` | `{}`)", b.xinput, b.keyboard);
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

std::string Expression(const std::string& binding)
{
  std::istringstream alternatives(binding);
  std::string expression;
  for (std::string chord; std::getline(alternatives, chord, '|');)
  {
    std::istringstream parts(chord);
    std::string combination;
    for (std::string token; std::getline(parts, token, '+');)
    {
      const auto source = Input(token);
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
  Config::SetCurrent(Config::GFX_EFB_SCALE, std::clamp(std::atoi(api->option("Resolution", "1")), 1, 3));
  Config::SetCurrent(Config::GFX_SHOW_FPS, std::string_view(api->option("ShowFPS", "0")) == "1");
  const auto dir = File::GetUserPath(D_CONFIG_IDX);
  File::CreateFullPath(dir);
  for (bool wii : {false, true})
  {
    Common::IniFile ini;
    const std::string file = dir + (wii ? "WiimoteNew.ini" : "GCPadNew.ini");
    ini.Load(file);
    auto* pad = ini.GetOrCreateSection(wii ? "Wiimote1" : "GCPad1");
    pad->Set("Device", "DInput/0/Keyboard Mouse");
    if (wii)
    {
      pad->Set("Source", 1);
      pad->Set("Extension", "Nunchuk");
    }
    for (auto& b : buttons)
    {
      const auto control = wii ? b.wii : b.gc;
      if (!*control)
        continue;
      const std::string binding = api->option(("Pad1/" + std::string(b.name)).c_str(), b.name);
      pad->Set(control, Expression(binding));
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
  std::vector<WoDolphinCheat> codes;
  for (const auto& code : ar)
    codes.push_back({code.name.c_str(), code.enabled});
  for (const auto& code : gecko)
    codes.push_back({code.name.c_str(), code.enabled});
  unsigned occupied = 0;
  for (int i = 1; i <= 10; ++i)
    if (State::GetUnixTimeOfSlot(i))
      occupied |= 1u << (i - 1);
  const int cmd = api->menu(window, occupied, codes.data(), static_cast<unsigned>(codes.size()));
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
    if (local.Save(path))
    {
      ActionReplay::ApplyCodes(ar, id, revision);
      Gecko::SetActiveCodes(gecko, id, revision);
    }
    else
      api->log(4, "cheats", "Could not save game codes");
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
  auto open = reinterpret_cast<OpenFunction>(GetProcAddress(dll, "wo_dolphin_open_v1"));
  if (!open || !(api = open()))
    return false;
  args.insert(args.end(), {"-p", "win32", "-u", api->user(), "-e", api->rom()});
  return true;
}

void Paths()
{
  if (!api)
    return;
  File::SetUserPath(D_STATESAVES_IDX, std::string(api->states()) + "/");
  File::SetUserPath(D_GCUSER_IDX, std::string(api->save()) + "/GC/");
  File::SetUserPath(D_WIIROOT_IDX, std::string(api->save()) + "/Wii/");
  File::CreateFullPath(File::GetUserPath(D_GCUSER_IDX));
  File::CreateFullPath(File::GetUserPath(D_WIIROOT_IDX));
}

void Configure()
{
  if (!api)
    return;
  Config::SetCurrent(Config::MAIN_GFX_BACKEND, std::string("Vulkan"));
  Config::SetCurrent(Config::MAIN_ENABLE_CHEATS, true);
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
    State::Save(sys, 1);
  if ((keys & 4) && State::GetUnixTimeOfSlot(1))
    State::Load(sys, 1);
  if (!menu && !(keys & 1))
    return false;
  Core::SetState(sys, Core::State::Paused);
  api->frame(0);
  const int cmd = Pause(static_cast<HWND>(hwnd));
  if (cmd == 2)
    return true;
  if (cmd == 3)
    sys.GetProcessorInterface().ResetButton_Tap();
  if (cmd > 20 && cmd <= 30)
    State::Save(sys, cmd - 20);
  if (cmd > 40 && cmd <= 50)
    State::Load(sys, cmd - 40);
  if (cmd > 60 && cmd <= 70)
    File::Delete(fmt::format("{}{}.s{:02d}", File::GetUserPath(D_STATESAVES_IDX),
                             SConfig::GetInstance().GetGameID(), cmd - 60));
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
