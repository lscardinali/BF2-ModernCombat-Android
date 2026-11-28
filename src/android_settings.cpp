// pc_settings.h without the PC settings screen: the values the port's hooks read. The Android app has its own settings
// (GameSettings.kt, the renderer's device tiers), and the game's own menu keeps volume and controls.
#include <SDL3/SDL.h>

#include <cstdlib>

#include <rex/runtime.h>

#include "pc_game_info.h"
#include "pc_settings.h"

namespace pcs {

namespace {
Settings g_settings;
}

void Configure(const GameInfo&, bool) {}
void InstallPadTap(rex::RuntimeConfig&) {}
const Settings& Get() { return g_settings; }
float ResolutionScale() { return 1.0f; }
int MsaaSamples() { return 1; }
// Bloom costs a chain of full-screen passes a phone with little memory cannot spare.
bool EffectEnabled(int) {
  static const bool on = SDL_GetSystemRAM() > 4096 && !std::getenv("BF2_LOW_TIER");
  return on;
}
int Anisotropy() { return 0; }
float Volume() { return 1.0f; }
double GuestRefreshHz() { return 60.0; }
bool MenuOpen() { return false; }
void RequestMenu() {}
void SetGameMenus(bool) {}
bool GameMenuEntry() { return false; }  // no PC SETTINGS line in the game's menus

}  // namespace pcs

const pcs::Theme* PcBf2Theme() { return nullptr; }
