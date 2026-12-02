#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "UI/Menu.hpp"
#include <Geode/Geode.hpp>

using namespace geode::prelude;

$on_mod(Loaded) {
    // Order matters: the table must exist before config can be applied to it, and both must be
    // ready before any hook calls MH("...").
    mh::Registry::get().build();
    mh::Registry::get().load();
    mh::ui::init();
    log::info("[MH] loaded with {} modules, menu key = {}", mh::Registry::get().all().size(), mh::menuKey);
}
