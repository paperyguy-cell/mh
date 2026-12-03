// HUD labels: FPS, CPS, attempt, best run, noclip accuracy, jumps, session time, clock, level info,
// progress, session deaths, run-from, attempt time. Hide All Labels hides the whole group.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <chrono>
#include <cmath>
#include <ctime>

using namespace geode::prelude;

namespace mh {

namespace {

using Clock = std::chrono::steady_clock;
const auto g_launch = Clock::now();

double nowSeconds() {
    using namespace std::chrono;
    return duration<double>(Clock::now().time_since_epoch()).count();
}

std::string hms(double secs) {
    int s = static_cast<int>(secs);
    return fmt::format("{:02}:{:02}:{:02}", s / 3600, (s / 60) % 60, s % 60);
}

std::string tFps(PlayLayer*) {
    static float fps = 60.f;
    float d = CCDirector::get()->getDeltaTime();
    if (d > 1e-5f) fps += (1.f / d - fps) * 0.1f;
    double interval = CCDirector::get()->getAnimationInterval();
    int target = interval > 0.0 ? static_cast<int>(std::lround(1.0 / interval)) : 0;
    return fmt::format("FPS: {:.0f} / {}", fps, target);
}

std::string tCps(PlayLayer*) {
    double now = nowSeconds();
    while (!run.clickTimes.empty() && now - run.clickTimes.front() > 1.0) run.clickTimes.pop_front();
    return fmt::format("CPS: {} | Clicks: {}", run.clickTimes.size(), run.attemptClicks);
}

std::string tAttempt(PlayLayer*) { return fmt::format("Attempt {} (this session)", run.sessionAttempts); }
std::string tBest(PlayLayer*) { return fmt::format("Best: {:.0f}% -> {:.0f}%", run.bestFrom, run.bestTo); }
std::string tNoclip(PlayLayer*) { return fmt::format("Noclip: {:.2f}% | Deaths: {}", run.accuracy(), run.noclipDeaths); }
std::string tJumps(PlayLayer*) { return fmt::format("Jumps: {}", run.jumps); }
std::string tSession(PlayLayer*) {
    return "Session: " + hms(std::chrono::duration<double>(Clock::now() - g_launch).count());
}
std::string tClock(PlayLayer*) {
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
#ifdef GEODE_IS_WINDOWS
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[24];
    std::strftime(buf, sizeof buf, MH("lbl_clock").optB("h24") ? "%H:%M:%S" : "%I:%M:%S %p", &tmv);
    return buf;
}
std::string tLevel(PlayLayer* pl) {
    auto* l = pl->m_level;
    if (!l) return "";
    return fmt::format("{} by {} (ID {})", l->m_levelName.c_str(), l->m_creatorName.c_str(), levelIdOf(l));
}
std::string tProgress(PlayLayer* pl) { return fmt::format("{:.2f}%", pl->getCurrentPercent()); }
std::string tDeaths(PlayLayer*) { return fmt::format("Deaths: {}", run.sessionDeaths); }
std::string tRunFrom(PlayLayer*) { return fmt::format("Run from: {:.0f}%", run.runFrom); }
std::string tAttemptTime(PlayLayer*) {
    int s = static_cast<int>(run.attemptTime);
    return fmt::format("Time: {}:{:02}", s / 60, s % 60);
}

std::string tReplay(PlayLayer*) { return replay::statusText(); }
std::string tInputs(PlayLayer*) { return replay::inputText(); }

struct LabelDef { char const* id; std::string (*text)(PlayLayer*); };
const LabelDef kDefs[] = {
    {"lbl_fps", tFps}, {"lbl_cps", tCps}, {"lbl_attempt", tAttempt}, {"lbl_best", tBest},
    {"lbl_noclip", tNoclip}, {"lbl_jumps", tJumps}, {"lbl_session", tSession}, {"lbl_clock", tClock},
    {"lbl_level", tLevel}, {"lbl_progress", tProgress}, {"lbl_deaths", tDeaths},
    {"lbl_run_from", tRunFrom}, {"lbl_attempt_time", tAttemptTime},
    {"replay_status", tReplay}, {"replay_inputs", tInputs},
};

} // namespace

void updateHud(PlayLayer* pl, float) {
    auto* ui = pl->m_uiLayer;
    if (!ui) return;

    auto* root = ui->getChildByID("mh-hud");
    if (!root) {
        root = CCNode::create();
        root->setID("mh-hud");
        ui->addChild(root, 900);
    }
    bool hidden = MH("hide_labels").enabled;
    root->setVisible(!hidden);
    if (hidden) return;

    static int frameCounter = 0;
    bool refreshText = (frameCounter++ % 4) == 0; // text at ~15 Hz, positions every frame

    CCSize win = CCDirector::get()->getWinSize();
    const float margin = 8.f;
    const CCPoint anchors[4] = {{0.f, 1.f}, {1.f, 1.f}, {0.f, 0.f}, {1.f, 0.f}};
    float used[4] = {kIndicatorReserve, 0.f, 0.f, 0.f}; // top-left leaves room for the indicator

    for (auto const& d : kDefs) {
        auto& m = Registry::get().at(d.id);
        auto* node = static_cast<CCLabelBMFont*>(root->getChildByID(d.id));
        if (!m.enabled) {
            if (node) node->setVisible(false);
            continue;
        }
        if (!node) {
            node = CCLabelBMFont::create("", "chatFont.fnt");
            node->setID(d.id);
            root->addChild(node);
            refreshText = true;
        }
        node->setVisible(true);
        if (refreshText) node->setString(d.text(pl).c_str());

        float scale = m.opt("scale");
        node->setScale(scale);
        node->setOpacity(static_cast<GLubyte>(255.f * m.opt("opacity")));

        int corner = m.optI("corner");
        if (corner >= 4) { // custom position (normalised)
            node->setAnchorPoint({0.5f, 0.5f});
            node->setPosition({m.opt("px") * win.width, m.opt("py") * win.height});
            continue;
        }
        node->setAnchorPoint(anchors[corner]);
        float x = (corner % 2 == 0) ? margin : win.width - margin;
        float y = (corner < 2) ? win.height - margin - used[corner] : margin + used[corner];
        node->setPosition({x, y});
        used[corner] += node->getContentSize().height * scale + 2.f;
    }

    // StartPos switcher label, bottom centre
    auto* spLabel = static_cast<CCLabelBMFont*>(root->getChildByID("mh-startpos"));
    if (!run.spText.empty()) {
        if (!spLabel) {
            spLabel = CCLabelBMFont::create("", "chatFont.fnt");
            spLabel->setID("mh-startpos");
            spLabel->setScale(0.55f);
            root->addChild(spLabel);
        }
        spLabel->setVisible(true);
        spLabel->setString(run.spText.c_str());
        spLabel->setPosition({win.width * 0.5f, 16.f});
    } else if (spLabel) {
        spLabel->setVisible(false);
    }
}

} // namespace mh
