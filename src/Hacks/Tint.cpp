#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <algorithm>

using namespace geode::prelude;

namespace mh {

void updateNoclipTint(PlayLayer* pl, float dt) {
    if (!pl->m_uiLayer) return;
    auto* node = static_cast<CCLayerColor*>(pl->m_uiLayer->getChildByID("mh-tint"));
    if (!node) {
        node = CCLayerColor::create({255, 0, 0, 0});
        node->setID("mh-tint");
        pl->m_uiLayer->addChild(node, -1);
    }
    run.flash = std::max(0.f, run.flash - dt * 4.f);
    auto& m = MH("noclip_tint");
    bool on = m.enabled && MH("noclip").enabled;
    float a = on ? 255.f * m.opt("opacity") * std::min(run.flash, 1.f) : 0.f;
    node->setOpacity(static_cast<GLubyte>(a));
}

} // namespace mh
