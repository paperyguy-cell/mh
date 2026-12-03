// Frame Stepper (freeze physics, advance one tick per keypress) and Hide Editor UI.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;
using namespace mh;

class $modify(MHStepper, GJBaseGameLayer) {
    void update(float dt) {
        if (MH("frame_stepper").enabled && typeinfo_cast<PlayLayer*>(this)) {
            if (!take(hk.step)) return;               // frozen until a step is requested
            GJBaseGameLayer::update(1.f / 240.f);     // exactly one physics tick
            return;
        }

        if (auto* editor = typeinfo_cast<LevelEditorLayer*>(this)) {
            static bool hiddenByUs = false;
            bool want = MH("hide_editor_ui").enabled;
            if (editor->m_editorUI) {
                if (want) {
                    editor->m_editorUI->setVisible(false);
                    hiddenByUs = true;
                } else if (hiddenByUs) {
                    editor->m_editorUI->setVisible(true);
                    hiddenByUs = false;
                }
            }
        }
        GJBaseGameLayer::update(dt);
    }
};
