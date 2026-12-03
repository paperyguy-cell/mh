// Replay engine: Record Macro, Play Macro, Append, Humanizer, Ghost Race, Macro Click Assist, Clickbot,
// status/input labels, and the macro file panel.
//
// Timing model: a "tick" is GD's physics step counter (GJGameState::m_currentProgress), which GD
// restores with checkpoints. Inputs are recorded when the game actually applies them, and played back
// by pressing/releasing the player buttons at the start of the matching tick.
//
// Macro Click Assist: when you press (or release) within N ticks BEFORE the macro's matching input, the
// engine holds your input and applies it on the macro's exact tick. A late click cannot be fixed (the
// moment has passed), so only early clicks are corrected.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace mh::replay {

namespace {

struct MInput { int tick; bool down; bool p2; };
struct MFrame { float x, y, rot; };

struct Macro {
    std::vector<MInput> inputs; // sorted by tick
    std::vector<MFrame> frames; // index = tick, player 1
    int levelId = 0;
    void clear() { inputs.clear(); frames.clear(); }
    void truncateFrom(int tick) {
        while (!inputs.empty() && inputs.back().tick >= tick) inputs.pop_back();
        size_t keep = static_cast<size_t>(std::max(0, tick));
        if (frames.size() > keep) frames.resize(keep);
    }
};

struct Pending { int tick; bool down; int player; };

struct State {
    Macro rec, loaded, ghost;
    std::vector<MInput> playInputs;
    size_t idx = 0;
    bool needSync = true, playBuilt = false, inject = false;
    std::vector<Pending> pending;
    bool held[2] = {false, false};
};

State& S() {
    static State s;
    return s;
}

// If the field name changes between game versions, fix it here.
int tickNow() {
    auto* pl = PlayLayer::get();
    return pl ? static_cast<int>(pl->m_gameState.m_currentProgress) : 0;
}

bool playing() { return MH("replay_play").enabled && !S().loaded.inputs.empty(); }

// ---- files ----------------------------------------------------------------------------------------

auto macroDir() { return Mod::get()->getSaveDir() / "macros"; }

bool saveMacro(Macro const& m, std::string const& name) {
    if (name.empty()) return false;
    auto dir = macroDir();
    (void)utils::file::createDirectoryAll(dir);

    std::string in, fr;
    in.reserve(m.inputs.size() * 12);
    for (auto const& i : m.inputs) in += fmt::format("{}:{}:{};", i.tick, i.down ? 1 : 0, i.p2 ? 1 : 0);
    fr.reserve(m.frames.size() * 20);
    for (auto const& f : m.frames) fr += fmt::format("{:.1f},{:.1f},{:.1f};", f.x, f.y, f.rot);

    matjson::Value root;
    root["format"] = std::string("mh-macro-1");
    root["level"] = static_cast<double>(m.levelId);
    root["tps"] = 240.0;
    root["inputs"] = in;
    root["frames"] = fr;
    auto r = utils::file::writeStringSafe(dir / (name + ".json"), root.dump());
    return r.isOk();
}

bool loadMacro(Macro& out, std::string const& name) {
    if (name.empty()) return false;
    auto text = utils::file::readString(macroDir() / (name + ".json"));
    if (text.isErr()) return false;
    auto parsed = matjson::parse(text.unwrap());
    if (parsed.isErr()) return false;
    auto root = std::move(parsed).unwrap();

    out.clear();
    out.levelId = static_cast<int>(root["level"].asDouble().unwrapOr(0.0));

    std::string in = root["inputs"].asString().unwrapOr(std::string());
    size_t i = 0;
    while (i < in.size()) {
        size_t semi = in.find(';', i);
        if (semi == std::string::npos) break;
        int t = 0, d = 0, p = 0;
        if (std::sscanf(in.substr(i, semi - i).c_str(), "%d:%d:%d", &t, &d, &p) == 3) {
            out.inputs.push_back({t, d != 0, p != 0});
        }
        i = semi + 1;
    }
    std::stable_sort(out.inputs.begin(), out.inputs.end(), [](MInput const& a, MInput const& b) { return a.tick < b.tick; });

    std::string fr = root["frames"].asString().unwrapOr(std::string());
    i = 0;
    while (i < fr.size()) {
        size_t semi = fr.find(';', i);
        if (semi == std::string::npos) break;
        float x = 0, y = 0, r = 0;
        if (std::sscanf(fr.substr(i, semi - i).c_str(), "%f,%f,%f", &x, &y, &r) == 3) out.frames.push_back({x, y, r});
        i = semi + 1;
    }
    return true;
}

// ---- injection ------------------------------------------------------------------------------------

void inject(PlayLayer* pl, int player, bool down) {
    PlayerObject* p = player ? pl->m_player2 : pl->m_player1;
    if (!p) return;
    S().inject = true;
    if (down) p->pushButton(PlayerButton::Jump);
    else p->releaseButton(PlayerButton::Jump);
    S().inject = false;
}

int nextEvent(int player, bool down, int from, int window) {
    auto const& in = S().loaded.inputs;
    auto it = std::lower_bound(in.begin(), in.end(), from, [](MInput const& i, int t) { return i.tick < t; });
    for (; it != in.end(); ++it) {
        if (it->tick - from > window) break;
        if ((it->p2 ? 1 : 0) == player && it->down == down) return it->tick;
    }
    return -1;
}

void buildPlay() {
    auto& s = S();
    s.playInputs = s.loaded.inputs;
    auto& hm = MH("humanizer");
    if (!hm.enabled) return;

    static std::mt19937 rng{std::random_device{}()};
    float maxMs = std::max(0.1f, hm.opt("jitter"));
    std::normal_distribution<float> gauss(0.f, maxMs * 0.5f); // 2 sigma = the chosen limit
    std::uniform_real_distribution<float> unit(0.f, 1.f);
    for (auto& e : s.playInputs) {
        float ms = std::clamp(gauss(rng), -maxMs, maxMs);
        float ticks = ms * 240.f / 1000.f;
        float fl = std::floor(ticks);
        int add = static_cast<int>(fl) + (unit(rng) < (ticks - fl) ? 1 : 0); // probabilistic rounding
        e.tick = std::max(0, e.tick + add);
    }
    int last[2] = {0, 0}; // keep each player's own input order intact
    for (auto& e : s.playInputs) {
        int p = e.p2 ? 1 : 0;
        e.tick = std::max(e.tick, last[p]);
        last[p] = e.tick;
    }
    std::stable_sort(s.playInputs.begin(), s.playInputs.end(), [](MInput const& a, MInput const& b) { return a.tick < b.tick; });
}

void syncPlayback(PlayLayer* pl, int cur) {
    auto& s = S();
    auto it = std::lower_bound(s.playInputs.begin(), s.playInputs.end(), cur, [](MInput const& i, int t) { return i.tick < t; });
    s.idx = static_cast<size_t>(it - s.playInputs.begin());
    bool held[2] = {false, false}; // buttons that should already be down at this tick
    for (size_t i = 0; i < s.idx; i++) held[s.playInputs[i].p2 ? 1 : 0] = s.playInputs[i].down;
    for (int p = 0; p < 2; p++) if (held[p]) inject(pl, p, true);
}

// ---- clickbot (synthesised clicks; no sample files needed) -----------------------------------------

FMOD::Sound* clickSound(bool down) {
    static FMOD::Sound* sounds[2] = {nullptr, nullptr};
    int slot = down ? 0 : 1;
    if (sounds[slot]) return sounds[slot];
    auto* engine = FMODAudioEngine::sharedEngine();
    if (!engine || !engine->m_system) return nullptr;

    const int rate = 44100;
    const int n = static_cast<int>(rate * (down ? 0.035f : 0.025f));
    std::vector<int16_t> pcm(static_cast<size_t>(n));
    uint32_t seed = down ? 0x1234567u : 0x7654321u;
    for (int k = 0; k < n; k++) {
        seed = seed * 1664525u + 1013904223u;
        float noise = static_cast<float>((seed >> 8) & 0xFFFF) / 32768.f - 1.f;
        float t = static_cast<float>(k) / static_cast<float>(rate);
        float env = std::exp(-t / (down ? 0.006f : 0.004f));
        float tone = std::sin(6.2831853f * (down ? 1900.f : 1300.f) * t);
        pcm[static_cast<size_t>(k)] = static_cast<int16_t>(32767.f * 0.7f * env * (0.65f * noise + 0.35f * tone));
    }

    FMOD_CREATESOUNDEXINFO ex{};
    ex.cbsize = sizeof(ex);
    ex.length = static_cast<unsigned int>(pcm.size() * sizeof(int16_t));
    ex.numchannels = 1;
    ex.defaultfrequency = rate;
    ex.format = FMOD_SOUND_FORMAT_PCM16;
    FMOD::Sound* snd = nullptr;
    if (engine->m_system->createSound(reinterpret_cast<char const*>(pcm.data()),
                                      FMOD_OPENMEMORY | FMOD_OPENRAW | FMOD_CREATESAMPLE, &ex, &snd) != FMOD_OK) {
        return nullptr;
    }
    sounds[slot] = snd;
    return snd;
}

void clickbot(bool down) {
    auto* engine = FMODAudioEngine::sharedEngine();
    if (!engine || !engine->m_system) return;
    FMOD::Sound* snd = clickSound(down);
    if (!snd) return;
    FMOD::Channel* ch = nullptr;
    if (engine->m_system->playSound(snd, nullptr, false, &ch) != FMOD_OK || !ch) return;

    static std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<float> u(-1.f, 1.f);
    auto& m = MH("clickbot");
    ch->setVolume(m.opt("volume") * (1.f + 0.1f * u(rng)));
    ch->setPitch(1.f + m.opt("variation") * u(rng));
}

// ---- ghost ----------------------------------------------------------------------------------------

void updateGhost(PlayLayer* pl) {
    auto& s = S();
    auto& m = MH("ghost_race");
    CCNode* layer = pl->m_objectLayer;
    if (!layer) return;

    bool on = m.enabled && !s.ghost.frames.empty();
    CCNode* node = layer->getChildByID("mh-ghost");
    if (!node) {
        if (!on) return;
        CCSprite* spr = CCSprite::createWithSpriteFrameName("player_01_001.png");
        if (spr) {
            node = spr;
        } else { // sprite frame not loaded: draw a translucent square instead
            auto* d = CCDrawNode::create();
            CCPoint v[4] = {{-15.f, -15.f}, {15.f, -15.f}, {15.f, 15.f}, {-15.f, 15.f}};
            d->drawPolygon(v, 4, ccColor4F{0.6f, 0.8f, 1.f, 0.5f}, 1.f, ccColor4F{0.6f, 0.8f, 1.f, 1.f});
            node = d;
        }
        node->setID("mh-ghost");
        layer->addChild(node, 800);
    }
    node->setVisible(on);
    if (!on) return;

    size_t t = static_cast<size_t>(std::max(0, tickNow()));
    if (t >= s.ghost.frames.size()) {
        node->setVisible(false);
        return;
    }
    auto const& f = s.ghost.frames[t];
    node->setPosition({f.x, f.y});
    node->setRotation(f.rot);
    if (auto* spr = typeinfo_cast<CCSprite*>(node)) spr->setOpacity(static_cast<GLubyte>(255.f * m.opt("opacity")));
}

// ---- panel ----------------------------------------------------------------------------------------

void drawPanel() {
    auto& s = S();
    static char name[64] = "macro";
    static std::string msg;

    float w = ImGui::GetContentRegionAvail().x - 12.f;
    float half = (w - 6.f) * 0.5f;
    ImGui::SetNextItemWidth(w);
    ImGui::InputTextWithHint("##macroname", "macro name", name, sizeof name);
    ImGui::Dummy({0.f, 4.f});

    if (ImGui::Button("Save recording", {half, 0.f})) {
        msg = saveMacro(s.rec, name) ? fmt::format("Saved {} inputs.", s.rec.inputs.size()) : "Save failed.";
    }
    ImGui::SameLine(0.f, 6.f);
    if (ImGui::Button("Load macro", {half, 0.f})) {
        if (loadMacro(s.loaded, name)) {
            s.playBuilt = false;
            msg = fmt::format("Loaded {} inputs.", s.loaded.inputs.size());
        } else {
            msg = "Load failed.";
        }
    }
    ImGui::Dummy({0.f, 4.f});
    if (ImGui::Button("Load as ghost", {half, 0.f})) {
        Macro tmp;
        if (loadMacro(tmp, name) && !tmp.frames.empty()) {
            s.ghost = std::move(tmp);
            msg = fmt::format("Ghost: {} ticks.", s.ghost.frames.size());
        } else {
            msg = "No position data in that file.";
        }
    }
    ImGui::SameLine(0.f, 6.f);
    if (ImGui::Button("Use recording", {half, 0.f})) {
        s.loaded = s.rec; // try the last run as the loaded macro / ghost source
        s.playBuilt = false;
        msg = fmt::format("Loaded the recording ({} inputs).", s.loaded.inputs.size());
    }
    ImGui::Dummy({0.f, 4.f});
    if (ImGui::Button("Clear recording", {w, 0.f})) {
        s.rec.clear();
        msg = "Recording cleared.";
    }
    ImGui::Dummy({0.f, 4.f});
    ImGui::TextDisabled("%s", statusText().c_str());
    if (!msg.empty()) ImGui::TextDisabled("%s", msg.c_str());
}

} // namespace

// ---- public API -----------------------------------------------------------------------------------

bool injecting() { return S().inject; }

bool filterInput(PlayerObject* p, bool down) {
    auto& s = S();
    if (s.inject) return false;
    auto* pl = PlayLayer::get();
    if (!pl) return false;
    if (playing()) return true; // the macro is driving; ignore the keyboard/mouse

    auto& assist = MH("click_assist");
    if (!assist.enabled || s.loaded.inputs.empty()) return false;

    int player = (p == pl->m_player2) ? 1 : 0;
    int cur = tickNow(), window = assist.optI("window");

    int pendingPress = -1;
    for (auto const& pd : s.pending) {
        if (pd.player == player && pd.down) pendingPress = std::max(pendingPress, pd.tick);
    }

    int target = -1;
    if (!down && pendingPress >= 0) {
        // Released before the held press even fired: fire the press, then release after it.
        int rel = nextEvent(player, false, cur, window);
        target = std::max(rel >= 0 ? rel : pendingPress + 1, pendingPress + 1);
    } else {
        int t = nextEvent(player, down, cur, window);
        if (t > cur) target = t; // early: hold until the macro's exact tick
    }
    if (target < 0) return false; // exactly on time, late, or nowhere near a macro input: pass through

    s.pending.push_back({target, down, player});
    markCheated();
    return true;
}

void onInput(PlayerObject* p, bool down) {
    auto* pl = PlayLayer::get();
    if (!pl) return;
    auto& s = S();
    int player = (p == pl->m_player2) ? 1 : 0;
    s.held[player] = down;
    if (MH("replay_record").enabled && !playing()) s.rec.inputs.push_back({tickNow(), down, player == 1});
    if (player == 0 && MH("clickbot").enabled) clickbot(down);
}

void onReset(PlayLayer* pl) {
    auto& s = S();
    int cur = tickNow();
    s.pending.clear();
    s.needSync = true;
    s.playBuilt = false;
    s.held[0] = s.held[1] = false;

    if (MH("replay_record").enabled && !playing()) {
        bool keep = pl->m_isPracticeMode || MH("replay_append").enabled;
        if (keep) s.rec.truncateFrom(cur); // continue from the checkpoint / start position
        else s.rec.clear();                // fresh attempt, fresh recording
        s.rec.levelId = levelIdOf(pl->m_level);
    }
}

void onTick(PlayLayer* pl) {
    auto& s = S();
    int cur = tickNow();

    if (MH("replay_record").enabled && !playing() && pl->m_player1) {
        size_t t = static_cast<size_t>(std::max(0, cur));
        if (s.rec.frames.size() <= t) s.rec.frames.resize(t + 1, MFrame{0.f, 0.f, 0.f});
        s.rec.frames[t] = {pl->m_player1->getPositionX(), pl->m_player1->getPositionY(), pl->m_player1->getRotation()};
    }

    if (playing()) {
        if (!s.playBuilt) {
            buildPlay();
            s.playBuilt = true;
            s.needSync = true;
        }
        if (s.needSync) {
            syncPlayback(pl, cur);
            s.needSync = false;
        }
        while (s.idx < s.playInputs.size() && s.playInputs[s.idx].tick <= cur) {
            MInput e = s.playInputs[s.idx++];
            inject(pl, e.p2 ? 1 : 0, e.down);
        }
        return;
    }
    s.playBuilt = false;

    for (size_t i = 0; i < s.pending.size();) { // click assist: apply held inputs on their tick
        if (s.pending[i].tick <= cur) {
            Pending pd = s.pending[i];
            s.pending.erase(s.pending.begin() + static_cast<std::ptrdiff_t>(i));
            inject(pl, pd.player, pd.down);
        } else {
            ++i;
        }
    }
}

void updateOverlay(PlayLayer* pl) {
    updateGhost(pl);
}

std::string statusText() {
    auto& s = S();
    if (playing()) return fmt::format("PLAY {}/{}", std::min(s.idx, s.playInputs.size()), s.playInputs.size());
    if (MH("replay_record").enabled) return fmt::format("REC {} inputs", s.rec.inputs.size());
    if (MH("click_assist").enabled) return fmt::format("ASSIST {} macro inputs", s.loaded.inputs.size());
    return "Replay idle";
}

std::string inputText() {
    auto& s = S();
    return fmt::format("P1 {}   P2 {}", s.held[0] ? "DOWN" : "up", s.held[1] ? "DOWN" : "up");
}

} // namespace mh::replay

$execute {
    mh::addWindowExtra(mh::Win::Replay, [] { mh::replay::drawPanel(); });
}
