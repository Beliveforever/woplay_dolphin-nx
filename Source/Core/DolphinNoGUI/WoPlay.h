// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Keep ownership of strings, containers and callbacks on their respective CRTs.
struct WoDolphinCheat
{
  const char* name;
  bool enabled;
};

struct WoDesktop
{
  const char* (*rom)();
  const char* (*user)();
  const char* (*save)();
  const char* (*states)();
  const char* (*option)(const char*, const char*);
  void (*loaded)();
  void (*frame)(int);
  void (*finish)(const char*);
  void (*log)(int, const char*, const char*);
  bool (*logging)(int);
  int (*menu)(void*, const char*, unsigned, unsigned, WoDolphinCheat*, unsigned);
  unsigned (*shortcuts)();
  const char* (*platform)();
  const char* (*platform_save)();
  const char* (*bios)();
  int (*imported)();
  const char* (*disc)(unsigned);
  const char* (*cheats)();
  const char* (*screenshots)();
};

#ifdef WOPLAY_WINDOWS
#include <string>
#include <vector>
namespace WoPlay
{
bool Open(std::vector<std::string>& args);
void Paths();
void Configure();
bool Update(void* hwnd, bool menu);
void Close(int result);
}  // namespace WoPlay
#endif
