#pragma once
#include "Core/Module.hpp"
#include <array>
#include <deque>
#include <functional>
#include <imgui.h>
#include <string>

namespace mh {

// ---- UI state (persisted in config.json) -------------------------------------------------------
inline float accent[3] = {0.231f, 0.510f, 0.965f}; // #3B82F6, user-customisable
inline bool  menuOpen = false;
inline int   menuKey = ImGuiKey_Tab;               // F1 always works as an alias
inline bool  showPlanned = false;                  // show roadmap entries that are not implemented yet
inline std::array<bool, kWinCount> winCollapsed{};
inline std::array<std::array<float, 2>, kWinCount> winPos = [] {
    std::array<std::array<float, 2>, kWinCount> a{};
    for (auto& p : a) p = {-1.f, -1.f}; // -1 = use the default layout
    return a;
}();

// Top-left corner space reserved for the cheat indicator; HUD labels start below it.
inline constexpr float kIndicatorReserve = 22.f;

// ---- Run state ----------------------------------------------------------------------------------
struct RunState {
    bool tripped = false;     // a gameplay-altering cheat was active during the current attempt
    // noclip
    uint64_t frames = 0, hitFrames = 0;
    int  noclipDeaths = 0;
    bool frameHit = false, prevHit = false;
    float flash = 0.f;
    bool forceKill = false;   // lets Suicide / Auto Kill bypass the noclip filter
    // HUD / stats
    int   jumps = 0, attemptClicks = 0, sessionAttempts = 0, sessionDeaths = 0;
    float runFrom = 0.f, bestFrom = 0.f, bestTo = 0.f, attemptTime = 0.f;
    std::deque<double> clickTimes; // steady-clock seconds of recent clicks (for CPS)
    float pulse = 0.f;             // click-reactive pulse, 1 -> 0
    bool  paused = false;
    std::string spText;            // StartPos switcher label, empty = hidden
    float accuracy() const { return frames ? 100.f * (1.f - float(hitFrames) / float(frames)) : 100.f; }
};
inline RunState run;

// ---- Hotkey edges -------------------------------------------------------------------------------
struct HotkeyEdges {
    bool suicide = false, step = false, spPrev = false, spNext = false, restart = false;
};
inline HotkeyEdges hk;
inline bool take(bool& flag) { bool v = flag; flag = false; return v; }

// ---- Safe Mode / cheat classification (SafeMode.cpp) ---------------------------------------------
Cheat activeLevel();
Cheat displayLevel();
void  tickCheats();
void  markCheated();
bool  blockSaves();

// ---- UI extension point -------------------------------------------------------------------------
using ExtraDraw = std::function<void()>;
void addWindowExtra(Win w, ExtraDraw draw);
// Drawn every frame (menu open or not): for always-on ImGui overlays such as the stats panel.
void addOverlayDraw(ExtraDraw draw);

} // namespace mh
