// Free Camera & Zoom Override: applied after the game positions its camera each frame, so it never
// accumulates. Zooming out may show the level edge because objects outside the game's own view are
// not loaded.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;
using namespace mh;

class $modify(MHCamera, GJBaseGameLayer) {
    void updateCamera(float dt) {
        GJBaseGameLayer::updateCamera(dt);

        auto& m = MH("free_camera");
        if (!m.enabled || !m_objectLayer || !typeinfo_cast<PlayLayer*>(this)) return;

        float z = m.opt("zoom");
        CCSize win = CCDirector::get()->getWinSize();
        CCPoint center{win.width * 0.5f, win.height * 0.5f};
        CCPoint pos = m_objectLayer->getPosition();
        m_objectLayer->setScale(m_objectLayer->getScale() * z);
        m_objectLayer->setPosition({center.x + (pos.x - center.x) * z + m.opt("panx"),
                                    center.y + (pos.y - center.y) * z + m.opt("pany")});
    }
};
