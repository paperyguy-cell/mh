// Unlock All Icons, No Shake Triggers.
#include "Core/Module.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GameManager.hpp>

using namespace geode::prelude;
using namespace mh;

class $modify(MHGameManager, GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        if (MH("unlock_all").enabled) return true;
        return GameManager::isIconUnlocked(id, type);
    }
    bool isColorUnlocked(int id, UnlockType type) {
        if (MH("unlock_all").enabled) return true;
        return GameManager::isColorUnlocked(id, type);
    }
};

class $modify(MHShake, GJBaseGameLayer) {
    void shakeCamera(float duration, float strength, float interval) {
        if (MH("no_shake").enabled) return;
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }
};
