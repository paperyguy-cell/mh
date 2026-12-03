// Unlock All Icons, No Shake Triggers.
#include "Core/Module.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CCTextInputNode.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GameStatsManager.hpp>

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

class $modify(MHStats, GameStatsManager) {
    bool isItemUnlocked(UnlockType type, int id) {
        if (MH("unlock_shop").enabled) return true; // local only: nothing is bought or granted online
        return GameStatsManager::isItemUnlocked(type, id);
    }
};

class $modify(MHTextInput, CCTextInputNode) {
    void setMaxLabelLength(int length) {
        CCTextInputNode::setMaxLabelLength(MH("text_length").enabled ? 9999 : length);
    }
};
