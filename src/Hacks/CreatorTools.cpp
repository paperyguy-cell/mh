// Creator window tools: One-Click Deco Stripper (adds a confirm-twice button to the Creator window
// while the editor is open).
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <imgui.h>
#include <vector>

using namespace geode::prelude;

namespace {

void stripDecoration(LevelEditorLayer* editor) {
    if (!editor || !editor->m_objects) return;
    std::vector<GameObject*> doomed;
    for (auto* obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (!obj) continue;
        if (obj->m_objectType != GameObjectType::Decoration) continue; // keep solids, hazards, triggers, everything else
        if (obj->m_objectID == 31) continue;                          // keep StartPos
        doomed.push_back(obj);
    }
    for (auto* obj : doomed) editor->removeObject(obj, true);
    log::info("[MH] stripped {} decoration objects", doomed.size());
}

} // namespace

$execute {
    mh::addWindowExtra(mh::Win::Creator, [] {
        if (!MH("deco_strip").enabled) return;
        auto* editor = LevelEditorLayer::get();
        if (!editor) {
            ImGui::TextDisabled("Open the editor to use the Deco Stripper.");
            return;
        }
        static double armedUntil = 0.0;
        double now = ImGui::GetTime();
        bool armed = now < armedUntil;
        float w = ImGui::GetContentRegionAvail().x - 12.f;
        if (ImGui::Button(armed ? "Click again to CONFIRM (no undo)" : "Strip decorations", {w, 0.f})) {
            if (armed) {
                stripDecoration(editor);
                armedUntil = 0.0;
            } else {
                armedUntil = now + 3.0;
            }
        }
    });
}
