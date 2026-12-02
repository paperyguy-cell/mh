// Auto-Save Backup Manager (rotating slots) and Auto Save.
// Backups go to <saveDir>/backups as <file>.slotN. Slot = (time / interval) % slots, so old backups
// are overwritten in rotation (no directory scanning or deleting needed) and a sidecar slotN.txt
// records the timestamp.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <Geode/loader/Dirs.hpp>
#include <algorithm>
#include <ctime>

using namespace geode::prelude;

namespace mh {

namespace {

std::string timestamp() {
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
#ifdef GEODE_IS_WINDOWS
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", &tmv);
    return buf;
}

void runBackup(int mins, int slots) {
    auto dir = Mod::get()->getSaveDir() / "backups";
    (void)utils::file::createDirectoryAll(dir);
    auto gdDir = dirs::getSaveDir();

    long long interval = std::max(1, mins) * 60LL;
    int slot = static_cast<int>((static_cast<long long>(std::time(nullptr)) / interval) % std::max(1, slots));

    int copied = 0;
    for (char const* name : {"CCLocalLevels.dat", "CCGameManager.dat"}) {
        auto data = utils::file::readBinary(gdDir / name);
        if (data.isErr()) continue;
        auto out = dir / fmt::format("{}.slot{}", name, slot);
        auto r = utils::file::writeBinarySafe(out, data.unwrap());
        if (r.isErr()) log::warn("[MH] backup of {} failed: {}", name, r.unwrapErr());
        else copied++;
    }
    if (copied > 0) {
        (void)utils::file::writeStringSafe(dir / fmt::format("slot{}.txt", slot), timestamp());
        log::info("[MH] backed up {} save file(s) to slot {}", copied, slot);
    }
}

} // namespace

void backupTick(float dt) {
    auto& m = MH("backup_manager");
    static float acc = 0.f;
    if (!m.enabled) { acc = 0.f; return; }
    acc += dt;
    if (acc < static_cast<float>(m.optI("mins")) * 60.f) return;
    acc = 0.f;
    runBackup(m.optI("mins"), m.optI("slots"));
}

void autoSaveTick(float dt) {
    auto& m = MH("auto_save");
    static float acc = 0.f;
    if (!m.enabled) { acc = 0.f; return; }
    acc += dt;
    if (acc < static_cast<float>(m.optI("mins")) * 60.f) return;
    acc = 0.f;
    if (auto* app = AppDelegate::get()) app->trySaveGame(false);
}

} // namespace mh
