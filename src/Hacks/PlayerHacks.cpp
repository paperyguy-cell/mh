// PlayLayer hooks: Noclip family, No Spikes / No Solids, Suicide, Auto Kill, Instant Complete,
// Instant Restart, Respawn Delay, Quick Restart, Auto Practice, Auto / Smart Checkpoints,
// Auto Clicker, Practice Music, run statistics, and the per-frame overlay updates.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>

using namespace geode::prelude;
using namespace mh;

class $modify(MHPlayerHacks, PlayLayer) {
    struct Fields {
        float cpTimer = 0.f, lastCpX = 0.f, clickTimer = 0.f;
        bool clickDown = false, practiceDone = false;
        std::vector<StartPosObject*> sp;
        int spIdx = 0; // 0 = no StartPos, 1..N = selected StartPos
    };

    void killPlayer() {
        run.forceKill = true; // bypasses the noclip filter below
        this->destroyPlayer(m_player1, nullptr);
        run.forceKill = false;
    }

    void afterDeath() {
        if (!m_player1 || !m_player1->m_isDead) return;
        if (MH("instant_restart").enabled) {
            this->stopAllActions(); // cancel the scheduled delayed reset so it can't fire twice
            this->delayedResetLevel();
        } else if (MH("retry_delay").enabled) {
            this->stopAllActions();
            this->runAction(CCSequence::create(
                CCDelayTime::create(MH("retry_delay").opt("secs")),
                CCCallFunc::create(this, callfunc_selector(PlayLayer::delayedResetLevel)),
                nullptr));
        }
    }

    void recordDeath() {
        if (m_player1 && m_player1->m_isDead) return; // already counted (dual mode calls twice)
        float pct = this->getCurrentPercent();
        if (pct > run.bestTo) {
            run.bestFrom = run.runFrom;
            run.bestTo = pct;
        }
        run.sessionDeaths++;
        heatmapLogDeath(this);
    }

    void destroyPlayer(PlayerObject* player, GameObject* obj) {
        if (run.forceKill || (obj && obj == m_anticheatSpike)) {
            recordDeath();
            PlayLayer::destroyPlayer(player, obj);
            afterDeath();
            return;
        }

        bool noclip = MH("noclip").enabled;
        bool skip = noclip
            || (obj && MH("no_spikes").enabled && obj->m_objectType == GameObjectType::Hazard)
            || (obj && MH("no_solids").enabled && obj->m_objectType == GameObjectType::Solid);

        if (skip) {
            markCheated();
            bool limitKill = false;
            if (noclip) {
                run.frameHit = true;
                run.flash = 1.f;
                limitKill = MH("noclip_limit").enabled && run.frames > 60 &&
                            run.accuracy() < MH("noclip_limit").opt("min");
            }
            if (!limitKill) return;
        }

        recordDeath();
        PlayLayer::destroyPlayer(player, obj);
        afterDeath();
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        run.sessionAttempts++;
        run.jumps = 0;
        run.attemptClicks = 0;
        run.attemptTime = 0.f;
        run.runFrom = this->getCurrentPercent();
        run.paused = false;
        m_fields->cpTimer = 0.f;
        m_fields->lastCpX = m_player1 ? m_player1->getPositionX() : 0.f;
        if (!m_isPracticeMode) {
            run.frames = 0;
            run.hitFrames = 0;
            run.noclipDeaths = 0;
            run.frameHit = run.prevHit = false;
            run.flash = 0.f;
        }
        replay::onReset(this);
    }

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        auto& sp = m_fields->sp;
        sp.clear();
        m_fields->spIdx = 0;
        if (m_objects) {
            for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
                if (obj && obj->m_objectID == 31) sp.push_back(static_cast<StartPosObject*>(obj)); // 31 = StartPos
            }
        }
        std::sort(sp.begin(), sp.end(), [](StartPosObject* a, StartPosObject* b) { return a->getPositionX() < b->getPositionX(); });
    }

    void cycleStartPos(int dir) {
        auto& sp = m_fields->sp;
        if (sp.empty()) return;
        int n = static_cast<int>(sp.size()) + 1;
        m_fields->spIdx = ((m_fields->spIdx + dir) % n + n) % n;
        this->setStartPosObject(m_fields->spIdx == 0 ? nullptr : sp[static_cast<size_t>(m_fields->spIdx - 1)]);
        this->resetLevel();
    }

    void startMusic() {
        bool practice = m_isPracticeMode;
        if (MH("practice_music").enabled) m_isPracticeMode = false; // the level song, not the practice loop
        PlayLayer::startMusic();
        m_isPracticeMode = practice;
    }

    void onQuit() {
        heatmapFlush();
        releaseCursor();
        PlayLayer::onQuit();
    }

    void autoCheckpoint(float dt) {
        if (!m_isPracticeMode || !m_player1 || m_player1->m_isDead) return;
        bool smart = MH("smart_checkpoint").enabled, timed = MH("auto_checkpoints").enabled;
        if (!smart && !timed) return;

        m_fields->cpTimer += dt;
        float x = m_player1->getPositionX();
        if (x < m_fields->lastCpX) m_fields->lastCpX = x; // respawned or restarted behind the last checkpoint

        bool due = (smart && x - m_fields->lastCpX >= MH("smart_checkpoint").opt("gap")) ||
                   (timed && m_fields->cpTimer >= MH("auto_checkpoints").opt("secs"));
        if (due) {
            this->markCheckpoint();
            m_fields->lastCpX = x;
            m_fields->cpTimer = 0.f;
        }
    }

    void autoClick(float dt) {
        if (!MH("auto_clicker").enabled || !m_player1 || m_player1->m_isDead) return;
        float half = 0.5f / std::max(1.f, MH("auto_clicker").opt("cps"));
        m_fields->clickTimer += dt;
        if (m_fields->clickTimer < half) return;
        m_fields->clickTimer -= half;
        m_fields->clickDown = !m_fields->clickDown;
        if (m_fields->clickDown) m_player1->pushButton(PlayerButton::Jump);
        else m_player1->releaseButton(PlayerButton::Jump);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        // Noclip accuracy is counted per rendered frame (hit frames / frames).
        run.frames++;
        run.attemptTime += dt;
        if (run.frameHit) {
            run.hitFrames++;
            if (!run.prevHit) run.noclipDeaths++;
        }
        run.prevHit = run.frameHit;
        run.frameHit = false;

        if (MH("auto_practice").enabled && !m_fields->practiceDone) {
            m_fields->practiceDone = true;
            if (!m_isPracticeMode) this->togglePracticeMode(true);
        }
        if (MH("instant_complete").enabled) {
            MH("instant_complete").enabled = false; // one-shot
            if (!m_hasCompletedLevel) {
                markCheated();
                this->levelComplete();
            }
        }
        if (take(hk.restart)) this->resetLevel();
        if (take(hk.suicide) && m_player1 && !m_player1->m_isDead) killPlayer();
        if (MH("auto_kill").enabled && m_player1 && !m_player1->m_isDead &&
            this->getCurrentPercent() >= MH("auto_kill").opt("pct")) {
            killPlayer();
        }

        autoCheckpoint(dt);
        autoClick(dt);

        if (take(hk.spPrev)) cycleStartPos(-1);
        if (take(hk.spNext)) cycleStartPos(1);
        if (MH("startpos_switcher").enabled && !m_fields->sp.empty()) {
            run.spText = fmt::format("< StartPos {}/{} >", m_fields->spIdx, m_fields->sp.size());
        } else {
            run.spText.clear();
        }
        replay::updateOverlay(this);

        updateNoclipTint(this, dt);
        updateCosmetics(this, dt);
        drawHitboxes(this);
        drawHeatmap(this);
        updateHud(this, dt);
        updateCursorLock();
    }
};
