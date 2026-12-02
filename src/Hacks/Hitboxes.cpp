// Hitbox Viewer. Draws object bounding rectangles (rotated hazards show their axis-aligned box) and
// the player's outer box plus an approximate inner box.
#include "Core/Module.hpp"
#include "Hacks/Hacks.hpp"

using namespace geode::prelude;

namespace mh {

namespace {
void box(CCDrawNode* n, CCRect const& r, ccColor4F fill, ccColor4F line, float thick) {
    CCPoint v[4] = {{r.getMinX(), r.getMinY()}, {r.getMaxX(), r.getMinY()}, {r.getMaxX(), r.getMaxY()}, {r.getMinX(), r.getMaxY()}};
    n->drawPolygon(v, 4, fill, thick, line);
}
ccColor4F withAlpha(ccColor4F c, float a) { c.a = a; return c; }
} // namespace

void drawHitboxes(PlayLayer* pl) {
    auto& m = MH("hitboxes");
    CCNode* layer = pl->m_objectLayer;
    if (!layer) return;

    auto* node = static_cast<CCDrawNode*>(layer->getChildByID("mh-hitboxes"));
    if (!node) {
        if (!m.enabled) return;
        node = CCDrawNode::create();
        node->setID("mh-hitboxes");
        layer->addChild(node, 1000);
    }

    bool dead = pl->m_player1 && pl->m_player1->m_isDead;
    bool show = m.enabled && (!m.optB("death_only") || dead);
    node->clear();
    node->setVisible(show);
    if (!show) return;

    const float fill = m.opt("fill");
    const float thick = m.opt("thick") * 0.6f;
    const ccColor4F red{1.f, 0.25f, 0.25f, 1.f}, blue{0.25f, 0.55f, 1.f, 1.f}, yellow{1.f, 0.85f, 0.2f, 1.f},
                    orange{1.f, 0.55f, 0.1f, 1.f}, cyan{0.2f, 0.95f, 0.95f, 1.f};

    // Visible area in object-layer coordinates
    float s = layer->getScale() < 0.01f ? 1.f : layer->getScale();
    CCSize win = CCDirector::get()->getWinSize();
    float left = -layer->getPositionX() / s - 60.f, right = left + win.width / s + 120.f;
    float bottom = -layer->getPositionY() / s - 60.f, top = bottom + win.height / s + 120.f;

    if (pl->m_objects) {
        for (auto* o : CCArrayExt<GameObject*>(pl->m_objects)) {
            if (!o) continue;
            CCPoint pos = o->getPosition();
            if (pos.x < left || pos.x > right || pos.y < bottom || pos.y > top) continue;

            ccColor4F c;
            switch (o->m_objectType) {
                case GameObjectType::Decoration: continue;
                case GameObjectType::Hazard: c = red; break;
                case GameObjectType::Solid:
                case GameObjectType::Slope: c = blue; break;
                case GameObjectType::Modifier: c = orange; break;
                default: c = yellow; break; // portals, orbs, pads, collectibles
            }
            box(node, o->getObjectRect(), withAlpha(c, fill), c, thick);
        }
    }

    for (PlayerObject* p : {pl->m_player1, pl->m_player2}) {
        if (!p) continue;
        CCRect outer = p->getObjectRect();
        ccColor4F pc = cyan;
        if (MH("velocity_trail").enabled && MH("velocity_trail").optB("hitbox")) {
            ccColor3B vc = velocityColor(p);
            pc = {vc.r / 255.f, vc.g / 255.f, vc.b / 255.f, 1.f};
        }
        box(node, outer, withAlpha(pc, fill), pc, thick);
        // Approximation of the smaller hazard-checking box (a quarter of the outer size).
        CCRect inner(outer.getMidX() - outer.size.width * 0.125f, outer.getMidY() - outer.size.height * 0.125f,
                     outer.size.width * 0.25f, outer.size.height * 0.25f);
        box(node, inner, withAlpha(blue, fill), blue, thick);
        if (m.optB("hide_player")) p->setVisible(false);
    }
}

} // namespace mh
