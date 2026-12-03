// Session Stats Panel: a click-through overlay in the top-right corner while you are in a level.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <imgui.h>

using namespace geode::prelude;

$execute {
    mh::addOverlayDraw([] {
        if (!MH("session_stats").enabled) return;
        auto* pl = PlayLayer::get();
        if (!pl) return;

        auto& io = ImGui::GetIO();
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12.f, 9.f});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0.f, 3.f});
        ImGui::SetNextWindowPos({io.DisplaySize.x - 12.f, 12.f}, ImGuiCond_Always, {1.f, 0.f});
        ImGui::SetNextWindowBgAlpha(0.55f);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                 ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
        if (ImGui::Begin("##mh-session", nullptr, flags)) {
            if (pl->m_level) ImGui::TextUnformatted(pl->m_level->m_levelName.c_str());
            ImGui::TextDisabled("Attempts   %d", mh::run.sessionAttempts);
            ImGui::TextDisabled("Deaths     %d", mh::run.sessionDeaths);
            ImGui::TextDisabled("Best       %.0f%% -> %.0f%%", mh::run.bestFrom, mh::run.bestTo);
            ImGui::TextDisabled("Clicks     %d", mh::run.attemptClicks);
            int s = static_cast<int>(mh::run.attemptTime);
            ImGui::TextDisabled("Attempt    %d:%02d", s / 60, s % 60);
        }
        ImGui::End();
        ImGui::PopStyleVar(2);
    });
}
