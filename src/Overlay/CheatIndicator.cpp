#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;
using namespace mh;

namespace {

ccColor4F colorOf(Cheat c) {
    switch (c) {
        case Cheat::None:     return {0.133f, 0.773f, 0.369f, 1.f}; // #22C55E
        case Cheat::Cosmetic: return {0.918f, 0.702f, 0.031f, 1.f}; // #EAB308
        default:              return {0.937f, 0.267f, 0.267f, 1.f}; // #EF4444
    }
}

const char* labelOf(Cheat c) {
    switch (c) {
        case Cheat::None:     return "Legit";
        case Cheat::Cosmetic: return "Cosmetic";
        default:              return "Cheated";
    }
}

} // namespace

class $modify(MHIndicatorLayer, PlayLayer) {
    struct Fields {
        int lastKey = -1;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        if (!m_uiLayer) return true;

        auto root = CCNode::create();
        root->setID("mh-indicator");
        auto winSize = CCDirector::get()->getWinSize();
        root->setPosition({kIndicatorReserve * 0.5f + 2.f, winSize.height - kIndicatorReserve * 0.5f - 2.f});

        auto dot = CCDrawNode::create();
        dot->setID("dot");
        root->addChild(dot);

        auto text = CCLabelBMFont::create("", "chatFont.fnt");
        text->setID("text");
        text->setScale(0.45f);
        text->setAnchorPoint({0.f, 0.5f});
        root->addChild(text);

        m_uiLayer->addChild(root, 999);
        refresh();
        return true;
    }

    void refresh() {
        if (!m_uiLayer) return;
        auto root = m_uiLayer->getChildByID("mh-indicator");
        if (!root) return;

        auto& mod = MH("cheat_indicator");
        root->setVisible(mod.enabled);
        if (!mod.enabled) return;

        Cheat level = displayLevel();
        int size = mod.optI("size");
        bool showText = mod.optB("text");
        int key = static_cast<int>(level) | (size << 4) | (static_cast<int>(showText) << 12);
        if (key == m_fields->lastKey) return; // only rebuild on change
        m_fields->lastKey = key;

        auto dot = static_cast<CCDrawNode*>(root->getChildByID("dot"));
        dot->clear();
        dot->drawDot({0.f, 0.f}, size * 0.5f, colorOf(level));

        auto text = static_cast<CCLabelBMFont*>(root->getChildByID("text"));
        text->setVisible(showText);
        text->setString(labelOf(level));
        text->setColor(ccColor3B{
            static_cast<GLubyte>(colorOf(level).r * 255.f),
            static_cast<GLubyte>(colorOf(level).g * 255.f),
            static_cast<GLubyte>(colorOf(level).b * 255.f)});
        text->setPosition({size * 0.5f + 6.f, 0.f});
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        refresh();
    }
};

class $modify(MHIndicatorEnd, EndLevelLayer) {
    void customSetup() {
        EndLevelLayer::customSetup();
        if (!m_mainLayer || !MH("cheat_indicator").enabled) return;

        Cheat level = displayLevel();
        auto winSize = CCDirector::get()->getWinSize();
        int size = MH("cheat_indicator").optI("size");

        auto root = CCNode::create();
        root->setID("mh-indicator-end");
        root->setPosition({winSize.width * 0.5f, 14.f});

        auto text = CCLabelBMFont::create(
            blockSaves() ? fmt::format("{} - Safe Mode: progress not saved", labelOf(level)).c_str() : labelOf(level),
            "chatFont.fnt");
        text->setScale(0.5f);
        text->setColor(ccColor3B{
            static_cast<GLubyte>(colorOf(level).r * 255.f),
            static_cast<GLubyte>(colorOf(level).g * 255.f),
            static_cast<GLubyte>(colorOf(level).b * 255.f)});
        root->addChild(text);

        auto dot = CCDrawNode::create();
        dot->drawDot({-(text->getContentSize().width * text->getScale() * 0.5f) - size * 0.5f - 6.f, 0.f},
                     size * 0.5f, colorOf(level));
        root->addChild(dot);

        m_mainLayer->addChild(root, 100);
    }
};
