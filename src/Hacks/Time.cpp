// One CCScheduler hook drives: FPS Bypass, Unfocused FPS Limit, Speedhack, Auto-Slowdown Zone,
// Audio Pitch, Mute On Unfocus, and the timers for Stream Mode / Backups / Auto Save.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <Geode/modify/CCScheduler.hpp>
#include <cmath>

#ifdef GEODE_IS_WINDOWS
#include <Windows.h>
#endif

using namespace geode::prelude;
using namespace mh;

namespace {

bool windowFocused() {
#ifdef GEODE_IS_WINDOWS
    return GetActiveWindow() != nullptr;
#else
    return true;
#endif
}

void applyFps() {
    static double original = 0.0; // GD's own interval, captured before we ever change anything
    static int last = 0;
    auto* director = CCDirector::sharedDirector();
    if (original == 0.0) original = director->getAnimationInterval();

    int want = MH("fps_bypass").enabled ? MH("fps_bypass").optI("fps") : 0;
    if (MH("unfocused_fps").enabled && !windowFocused()) want = MH("unfocused_fps").optI("fps");
    if (want == last) return;
    last = want;
    if (want > 0) {
        CCApplication::sharedApplication()->toggleVerticalSync(false);
        director->setAnimationInterval(1.0 / want);
    } else {
        director->setAnimationInterval(original);
    }
}

FMOD::ChannelGroup* masterGroup() {
    auto* engine = FMODAudioEngine::sharedEngine();
    if (!engine || !engine->m_system) return nullptr;
    FMOD::ChannelGroup* group = nullptr;
    if (engine->m_system->getMasterChannelGroup(&group) != FMOD_OK) return nullptr;
    return group;
}

void applyPitch(float pitch) {
    static float last = 1.f;
    if (std::fabs(pitch - last) < 1e-4f) return;
    last = pitch;
    if (auto* g = masterGroup()) g->setPitch(pitch);
}

void applyMute() {
    static bool muted = false;
    bool want = MH("mute_unfocused").enabled && !windowFocused();
    if (want == muted) return;
    muted = want;
    if (auto* g = masterGroup()) g->setMute(want);
}

} // namespace

class $modify(MHScheduler, CCScheduler) {
    void update(float dt) {
        applyFps();
        applyMute();

        bool sh = MH("speedhack").enabled;
        float speed = sh ? MH("speedhack").opt("speed") : 1.f;

        if (MH("auto_slowdown").enabled) {
            if (auto* pl = PlayLayer::get()) {
                float pct = pl->getCurrentPercent();
                auto& m = MH("auto_slowdown");
                if (pct >= m.opt("start") && pct <= m.opt("end")) speed = m.opt("speed");
            }
        }

        applyPitch(MH("speed_pitch").enabled ? speed : 1.f);

        privacyTick(dt);
        backupTick(dt);
        autoSaveTick(dt);

        CCScheduler::update(dt * speed);
    }
};
