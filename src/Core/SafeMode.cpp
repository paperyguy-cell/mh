#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

namespace mh {

Cheat activeLevel() {
    Cheat worst = Cheat::None;
    for (auto& m : Registry::get().all()) {
        if (m->enabled && m->cheat > worst) worst = m->cheat;
    }
    return worst;
}

Cheat displayLevel() {
    return run.tripped ? Cheat::Gameplay : activeLevel();
}

void tickCheats() {
    if (activeLevel() == Cheat::Gameplay) run.tripped = true;
}

void markCheated() {
    run.tripped = true;
}

bool blockSaves() {
    return MH("force_safe").enabled || (MH("auto_safe").enabled && run.tripped);
}

} // namespace mh

using namespace mh;

class $modify(MHSafePlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        run.tripped = false;
        return PlayLayer::init(level, dontCreateObjects);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        // The Red state is per attempt. Practice mode can't produce a legit completion anyway,
        // so it keeps the latch.
        if (!m_isPracticeMode) run.tripped = false;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        tickCheats();
    }

    void levelComplete() {
        if (!blockSaves()) {
            PlayLayer::levelComplete();
            return;
        }
        // Test mode makes the game skip rewards, stats and percentage saving.
        bool old = m_isTestMode;
        m_isTestMode = true;
        PlayLayer::levelComplete();
        m_isTestMode = old;
    }
};

// Second layer: even if something slips past levelComplete, never write a percentage.
class $modify(MHSafeLevel, GJGameLevel) {
    void savePercentage(int percent, bool isPracticeMode, int clicks, int attempts, bool isChkValid) {
        if (blockSaves()) return;
        GJGameLevel::savePercentage(percent, isPracticeMode, clicks, attempts, isChkValid);
    }
};
