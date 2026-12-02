// Stream / Privacy Mode: every ~third of a second, scan the running scene for text labels that show
// your username or a level ID and mask them. Works on any screen (menu, profile, level info) without
// hooking each layer. Masked text stays masked until that screen is rebuilt.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <string>

using namespace geode::prelude;

namespace mh {

namespace {

void maskTree(CCNode* node, std::string const& name, int depth) {
    if (!node || depth > 48) return;

    if (auto* label = typeinfo_cast<CCLabelBMFont*>(node)) {
        std::string text = label->getString();
        if (!name.empty() && text == name) label->setString("Hidden");
        else if (text.rfind("ID:", 0) == 0 && text != "ID: ******") label->setString("ID: ******");
    }
    if (auto* kids = node->getChildren()) {
        for (auto* child : CCArrayExt<CCNode*>(kids)) maskTree(child, name, depth + 1);
    }
}

} // namespace

void privacyTick(float) {
    if (!MH("stream_mode").enabled) return;
    static int frame = 0;
    if (++frame % 20 != 0) return;

    auto* scene = CCDirector::get()->getRunningScene();
    if (!scene) return;
    std::string name = GameManager::get()->m_playerName.c_str();
    maskTree(scene, name, 0);
}

} // namespace mh
