// Death Heatmap: logs death positions per level ID into <saveDir>/heatmap.json and draws translucent
// dots in the level. File layout: {"<levelId>": "x,y;x,y;..."} (kept as a string per level so the
// whole file is plain JSON). Editor rendering is not done yet.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <cstdlib>
#include <vector>

using namespace geode::prelude;

namespace mh {

namespace {

struct Pt { float x, y; };

matjson::Value g_root;
bool g_rootLoaded = false;
int  g_levelId = -1;
std::vector<Pt> g_pts;
int  g_unsaved = 0;

auto heatPath() { return Mod::get()->getSaveDir() / "heatmap.json"; }

void ensureRoot() {
    if (g_rootLoaded) return;
    g_rootLoaded = true;
    auto text = utils::file::readString(heatPath());
    if (text.isErr()) return;
    auto parsed = matjson::parse(text.unwrap());
    if (parsed.isOk()) g_root = std::move(parsed).unwrap();
}

void loadLevel(int id) {
    if (id == g_levelId) return;
    if (g_levelId > 0) heatmapFlush();
    g_levelId = id;
    g_pts.clear();
    g_unsaved = 0;
    ensureRoot();

    std::string key = std::to_string(id);
    if (!g_root.contains(key)) return;
    std::string s = g_root[key].asString().unwrapOr(std::string());
    size_t i = 0;
    while (i < s.size()) {
        size_t semi = s.find(';', i);
        if (semi == std::string::npos) break;
        std::string tok = s.substr(i, semi - i);
        size_t comma = tok.find(',');
        if (comma != std::string::npos) {
            g_pts.push_back({std::strtof(tok.c_str(), nullptr), std::strtof(tok.c_str() + comma + 1, nullptr)});
        }
        i = semi + 1;
    }
}

} // namespace

void heatmapFlush() {
    if (g_levelId <= 0 || g_unsaved == 0) return;
    std::string s;
    size_t start = g_pts.size() > 4000 ? g_pts.size() - 4000 : 0; // keep the newest 4000 points
    for (size_t i = start; i < g_pts.size(); i++) s += fmt::format("{:.0f},{:.0f};", g_pts[i].x, g_pts[i].y);
    g_root[std::to_string(g_levelId)] = s;
    auto r = utils::file::writeStringSafe(heatPath(), g_root.dump());
    if (r.isErr()) log::warn("[MH] failed to write heatmap: {}", r.unwrapErr());
    g_unsaved = 0;
}

void heatmapLogDeath(PlayLayer* pl) {
    if (!MH("death_heatmap").enabled || !pl->m_player1) return;
    int id = levelIdOf(pl->m_level);
    if (id <= 0) return;
    loadLevel(id);
    g_pts.push_back({pl->m_player1->getPositionX(), pl->m_player1->getPositionY()});
    if (++g_unsaved >= 10) heatmapFlush();
}

void drawHeatmap(PlayLayer* pl) {
    auto& m = MH("death_heatmap");
    CCNode* layer = pl->m_objectLayer;
    if (!layer) return;

    auto* node = static_cast<CCDrawNode*>(layer->getChildByID("mh-heat"));
    if (!node) {
        if (!m.enabled) return;
        node = CCDrawNode::create();
        node->setID("mh-heat");
        layer->addChild(node, 900);
    }
    node->clear();
    node->setVisible(m.enabled);
    if (!m.enabled) return;

    int id = levelIdOf(pl->m_level);
    if (id <= 0) return;
    loadLevel(id);

    float s = layer->getScale() < 0.01f ? 1.f : layer->getScale();
    CCSize win = CCDirector::get()->getWinSize();
    float left = -layer->getPositionX() / s - 60.f, right = left + win.width / s + 120.f;
    float bottom = -layer->getPositionY() / s - 60.f, top = bottom + win.height / s + 120.f;

    const float radius = m.opt("radius");
    const ccColor4F color{1.f, 0.25f, 0.1f, m.opt("opacity")};
    int drawn = 0;
    for (auto const& p : g_pts) {
        if (p.x < left || p.x > right || p.y < bottom || p.y > top) continue;
        node->drawDot({p.x, p.y}, radius, color);
        if (++drawn >= 700) break; // keep the draw cost bounded
    }
}

} // namespace mh
