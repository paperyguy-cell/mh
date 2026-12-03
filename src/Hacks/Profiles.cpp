// Config Profiles: save the current setup under a name and load it back later. Works by copying
// config.json to <configDir>/profiles/<name>.json and back.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <imgui.h>
#include <string>

using namespace geode::prelude;

namespace {

auto profilesDir() { return Mod::get()->getConfigDir() / "profiles"; }
auto configFile() { return Mod::get()->getConfigDir() / "config.json"; }

void drawPanel() {
    if (!MH("profiles").enabled) return;
    static char name[48] = "default";
    static std::string msg;

    float w = ImGui::GetContentRegionAvail().x - 12.f;
    float half = (w - 6.f) * 0.5f;
    ImGui::SetNextItemWidth(w);
    ImGui::InputTextWithHint("##profilename", "profile name", name, sizeof name);
    ImGui::Dummy({0.f, 4.f});

    if (ImGui::Button("Save profile", {half, 0.f})) {
        mh::Registry::get().save();
        auto text = utils::file::readString(configFile());
        if (text.isOk() && name[0] != '\0') {
            (void)utils::file::createDirectoryAll(profilesDir());
            auto r = utils::file::writeStringSafe(profilesDir() / (std::string(name) + ".json"), text.unwrap());
            msg = r.isOk() ? "Profile saved." : "Save failed.";
        } else {
            msg = "Save failed.";
        }
    }
    ImGui::SameLine(0.f, 6.f);
    if (ImGui::Button("Load profile", {half, 0.f})) {
        auto text = utils::file::readString(profilesDir() / (std::string(name) + ".json"));
        if (text.isOk()) {
            (void)utils::file::writeStringSafe(configFile(), text.unwrap());
            mh::Registry::get().load();
            msg = "Profile loaded.";
        } else {
            msg = "No profile with that name.";
        }
    }
    if (!msg.empty()) {
        ImGui::Dummy({0.f, 4.f});
        ImGui::TextDisabled("%s", msg.c_str());
    }
}

} // namespace

$execute {
    mh::addWindowExtra(mh::Win::Advanced, [] { drawPanel(); });
}
