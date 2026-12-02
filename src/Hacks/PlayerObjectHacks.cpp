// Jump Hack, Input Debounce Filter, click counters (CPS / jumps / pulse), No Death Effect,
// No Respawn Flash.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <Geode/modify/PlayerObject.hpp>
#include <chrono>

using namespace geode::prelude;
using namespace mh;

namespace {

double nowSeconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// Per-player debounce state (index 0 = player 1, 1 = player 2).
double g_lastPress[2] = {-1.0, -1.0};
bool   g_ignored[2] = {false, false};

} // namespace

class $modify(MHPlayerObject, PlayerObject) {
    bool pushButton(PlayerButton button) {
        auto* pl = PlayLayer::get();
        if (pl && (this == pl->m_player1 || this == pl->m_player2)) {
            int idx = (this == pl->m_player2) ? 1 : 0;

            if (MH("input_debounce").enabled) {
                double now = nowSeconds();
                double window = MH("input_debounce").opt("ms") / 1000.0;
                if (g_lastPress[idx] >= 0.0 && now - g_lastPress[idx] < window) {
                    g_ignored[idx] = true; // swallow this press and its matching release
                    markCheated();
                    return false;
                }
                g_lastPress[idx] = now;
                g_ignored[idx] = false;
            }

            if (idx == 0) {
                run.jumps++;
                run.attemptClicks++;
                run.clickTimes.push_back(nowSeconds());
                run.pulse = 1.f;
            }
            if (MH("jump_hack").enabled) {
                markCheated();
                m_isOnGround = true; // the game thinks we are grounded, so the input jumps
            }
        }
        return PlayerObject::pushButton(button);
    }

    bool releaseButton(PlayerButton button) {
        auto* pl = PlayLayer::get();
        if (pl && MH("input_debounce").enabled && (this == pl->m_player1 || this == pl->m_player2)) {
            int idx = (this == pl->m_player2) ? 1 : 0;
            if (g_ignored[idx]) {
                g_ignored[idx] = false;
                return false;
            }
        }
        return PlayerObject::releaseButton(button);
    }

    void playDeathEffect() {
        if (MH("no_death_effect").enabled) {
            this->setVisible(false);
            return;
        }
        PlayerObject::playDeathEffect();
    }

    void playSpawnEffect() {
        if (MH("no_respawn_flash").enabled) return;
        PlayerObject::playSpawnEffect();
    }
};
