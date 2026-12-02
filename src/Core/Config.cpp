#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <chrono>

using namespace geode::prelude;

namespace mh {

static double nowSeconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// If Geode's path types change again, adapt this one line.
static auto configPath() { return Mod::get()->getConfigDir() / "config.json"; }

void Registry::save() {
    matjson::Value root;
    for (auto& m : m_mods) {
        auto& e = root["modules"][m->id];
        e["enabled"] = m->enabled;
        for (auto& o : m->opts) e["opts"][o.key] = static_cast<double>(o.value);
    }
    root["ui"]["accent_r"] = static_cast<double>(accent[0]);
    root["ui"]["accent_g"] = static_cast<double>(accent[1]);
    root["ui"]["accent_b"] = static_cast<double>(accent[2]);
    root["ui"]["menu_key"] = static_cast<double>(menuKey);
    root["ui"]["show_planned"] = showPlanned;
    for (size_t i = 0; i < kWinCount; i++) {
        auto& w = root["ui"]["windows"][std::to_string(i)];
        w["x"] = static_cast<double>(winPos[i][0]);
        w["y"] = static_cast<double>(winPos[i][1]);
        w["collapsed"] = winCollapsed[i];
    }

    auto r = utils::file::writeStringSafe(configPath(), root.dump());
    if (r.isErr()) log::warn("[MH] failed to write config: {}", r.unwrapErr());
    m_dirty = false;
    m_lastSave = nowSeconds();
}

void Registry::flushIfDirty() {
    if (m_dirty && nowSeconds() - m_lastSave > 1.0) save();
}

void Registry::load() {
    auto text = utils::file::readString(configPath());
    if (text.isErr()) return;
    auto parsed = matjson::parse(text.unwrap());
    if (parsed.isErr()) {
        log::warn("[MH] config.json is corrupt, using defaults");
        return;
    }
    auto root = std::move(parsed).unwrap();

    if (root.contains("modules")) {
        auto mods = root["modules"];
        for (auto& m : m_mods) {
            if (!mods.contains(m->id)) continue;
            auto e = mods[m->id];
            m->enabled = e["enabled"].asBool().unwrapOr(m->enabled);
            if (!e.contains("opts")) continue;
            auto os = e["opts"];
            for (auto& o : m->opts) {
                if (os.contains(o.key)) o.value = static_cast<float>(os[o.key].asDouble().unwrapOr(o.value));
            }
        }
    }
    if (root.contains("ui")) {
        auto ui = root["ui"];
        accent[0] = static_cast<float>(ui["accent_r"].asDouble().unwrapOr(accent[0]));
        accent[1] = static_cast<float>(ui["accent_g"].asDouble().unwrapOr(accent[1]));
        accent[2] = static_cast<float>(ui["accent_b"].asDouble().unwrapOr(accent[2]));
        menuKey = static_cast<int>(ui["menu_key"].asDouble().unwrapOr(menuKey));
        showPlanned = ui["show_planned"].asBool().unwrapOr(showPlanned);
        if (ui.contains("windows")) {
            auto ws = ui["windows"];
            for (size_t i = 0; i < kWinCount; i++) {
                auto key = std::to_string(i);
                if (!ws.contains(key)) continue;
                auto w = ws[key];
                winPos[i][0] = static_cast<float>(w["x"].asDouble().unwrapOr(winPos[i][0]));
                winPos[i][1] = static_cast<float>(w["y"].asDouble().unwrapOr(winPos[i][1]));
                winCollapsed[i] = w["collapsed"].asBool().unwrapOr(false);
            }
        }
    }
}

} // namespace mh
