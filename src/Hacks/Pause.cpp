// Pause Countdown, and releases a locked cursor while the pause menu is open.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <Geode/modify/PauseLayer.hpp>

using namespace geode::prelude;
using namespace mh;

class $modify(MHPause, PauseLayer) {
    struct Fields {
        int left = 0;
    };

    void customSetup() {
        PauseLayer::customSetup();
        run.paused = true;
        releaseCursor();
    }

    void onResume(CCObject* sender) {
        if (!MH("pause_countdown").enabled) {
            run.paused = false;
            PauseLayer::onResume(sender);
            return;
        }
        if (m_fields->left > 0) return; // already counting

        m_fields->left = MH("pause_countdown").optI("secs");
        this->setVisible(false);

        auto* scene = CCDirector::get()->getRunningScene();
        auto size = CCDirector::get()->getWinSize();
        auto* label = CCLabelBMFont::create(std::to_string(m_fields->left).c_str(), "bigFont.fnt");
        label->setID("mh-countdown");
        label->setPosition({size.width * 0.5f, size.height * 0.5f});
        if (scene) scene->addChild(label, 10000);
        this->schedule(schedule_selector(MHPause::tick), 1.f);
    }

    void tick(float) {
        auto* scene = CCDirector::get()->getRunningScene();
        auto* label = scene ? static_cast<CCLabelBMFont*>(scene->getChildByID("mh-countdown")) : nullptr;
        if (--m_fields->left > 0) {
            if (label) label->setString(std::to_string(m_fields->left).c_str());
            return;
        }
        this->unschedule(schedule_selector(MHPause::tick));
        if (label) label->removeFromParent();
        run.paused = false;
        PauseLayer::onResume(nullptr);
    }
};
