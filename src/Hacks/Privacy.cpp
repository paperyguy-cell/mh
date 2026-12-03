// Scene scan, every ~third of a second:
//  - Stream / Privacy Mode masks labels that show your username or a level ID.
//  - Text Length Bypass raises the limit on text input boxes (the game's setter is inline, so it is
//    called directly instead of hooked).
// Works on any screen without hooking each layer. Masked text stays masked until that screen is rebuilt.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <string>

using namespace geode::prelude;

namespace mh {

namespace {

void maskTree(CCNode* node, std::string const& name, bool mask, bool lengths, int depth) {
    if (!node || depth > 48) return;

    if (lengths) {
        if (auto* input = typeinfo_cast<CCTextInputNode*>(node)) input->setMaxLabelLength(9999);
    }

    if (mask) if (auto* label = typeinfo_cast<CCLabelBMFont*>(node)) {
        std::string text = label->getString();
        if (!name.empty() && text == name) label->setString("Hidden");
        else if (text.rfind("ID:", 0) == 0 && text != "ID: ******") label->setString("ID: ******");
    }
    if (auto* kids = node->getChildren()) {
        for (auto* child : CCArrayExt<CCNode*>(kids)) maskTree(child, name, mask, lengths, depth + 1);
    }
}

} // namespace

void privacyTick(float) {
    bool mask = MH("stream_mode").enabled;
    bool lengths = MH("text_length").enabled;
    if (!mask && !lengths) return;
    static int frame = 0;
    if (++frame % 20 != 0) return;

    auto* scene = CCDirector::get()->getRunningScene();
    if (!scene) return;
    std::string name = GameManager::get()->m_playerName.c_str();
    maskTree(scene, name, mask, lengths, 0);
}

} // namespace mh
