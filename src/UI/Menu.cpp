#include "UI/Menu.hpp"
#include "UI/Theme.hpp"
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <imgui-cocos.hpp>
#include <algorithm>
#include <array>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#ifdef GEODE_IS_WINDOWS
#include <Windows.h>
#endif

using namespace geode::prelude;

namespace mh {

namespace {
using ExtraList = std::array<std::vector<ExtraDraw>, kWinCount>;
ExtraList& extras() {
    static ExtraList s;
    return s;
}
} // namespace

namespace {
std::vector<ExtraDraw>& overlays() {
    static std::vector<ExtraDraw> v;
    return v;
}
} // namespace

void addOverlayDraw(ExtraDraw draw) {
    overlays().push_back(std::move(draw));
}

void addWindowExtra(Win w, ExtraDraw draw) {
    extras()[static_cast<size_t>(w)].push_back(std::move(draw));
}

namespace ui {
namespace {

constexpr float kW = 252.f;        // window width
constexpr float kHeader = 38.f;
constexpr float kRow = 30.f;
constexpr float kRound = 9.f;
constexpr float kOpenDur = 0.34f;  // seconds
constexpr float kCloseDur = 0.20f;
constexpr float kStagger = 0.07f;  // delay between windows, as a fraction of the animation

struct WinDef { Win w; const char* title; };
constexpr WinDef kWins[] = {
    {Win::Bypass,    "Bypass"},
    {Win::Player,    "Player"},
    {Win::Visuals,   "Visuals"},
    {Win::Labels,    "Labels & HUD"},
    {Win::Creator,   "Creator"},
    {Win::Replay,    "Replay & Recorder"},
    {Win::Universal, "Universal"},
    {Win::Advanced,  "2.2 & Advanced"},
};
constexpr size_t kWinDefs = sizeof(kWins) / sizeof(kWins[0]);

float   g_phase = 0.f;               // 0 = closed, 1 = fully open (linear; eased per window)
char    g_filter[64] = "";
Option* g_bindingOpt = nullptr;
bool    g_bindingMenu = false;
bool    g_wasOpen = false;

struct Rect { ImVec2 min{}, max{}; bool valid = false; };
std::array<Rect, kWinCount> g_rect;

// ---- helpers ------------------------------------------------------------------------------------

float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
float easeOut(float t) { float u = 1.f - t; return 1.f - u * u * u; }
float approach(float cur, float target, float rate, float dt) { return cur + (target - cur) * (1.f - std::exp(-rate * dt)); }

ImVec4 acc(float a = 1.f) { return {accent[0], accent[1], accent[2], a}; }
ImVec4 mix(ImVec4 a, ImVec4 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t}; }
// Manual draw-list colours do not follow the style alpha, so fold it in here (drives the fade).
ImU32 U(ImVec4 c) { c.w *= ImGui::GetStyle().Alpha; return ImGui::ColorConvertFloat4ToU32(c); }

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

std::string keyName(float v) {
    int k = (int)v;
    return k == 0 ? "None" : ImGui::GetKeyName((ImGuiKey)k);
}

std::string valueText(Option const& o) {
    char buf[64];
    switch (o.kind) {
        case Option::Kind::Float: std::snprintf(buf, sizeof buf, o.fmt.c_str(), o.value); return buf;
        case Option::Kind::Int:   std::snprintf(buf, sizeof buf, o.fmt.c_str(), (int)o.value); return buf;
        case Option::Kind::Choice: {
            if (o.choices.empty()) return "";
            size_t i = std::min<size_t>((size_t)o.value, o.choices.size() - 1);
            return o.choices[i];
        }
        default: return "";
    }
}

void boldText(ImDrawList* dl, ImVec2 p, ImU32 col, const char* t) {
    dl->AddText(p, col, t);
    dl->AddText({p.x + 0.7f, p.y}, col, t);
}

void drawGear(ImDrawList* dl, ImVec2 c, float rot, ImU32 col) {
    dl->AddCircle(c, 3.2f, col, 14, 1.6f);
    for (int i = 0; i < 8; i++) {
        float a = rot + i * 0.785398f;
        float cx = std::cos(a), cy = std::sin(a);
        dl->AddLine({c.x + cx * 4.4f, c.y + cy * 4.4f}, {c.x + cx * 6.6f, c.y + cy * 6.6f}, col, 2.2f);
    }
}

bool isVisible(Module const& m) { return showPlanned || m.status != Status::Planned; }

// ---- option widgets -----------------------------------------------------------------------------

bool drawOption(Option& o) {
    using K = Option::Kind;
    bool changed = false;
    float w = ImGui::GetContentRegionAvail().x - 12.f;
    ImGui::PushID(o.key.c_str());
    ImGui::SetNextItemWidth(w);

    switch (o.kind) {
        case K::Float: {
            std::string f = o.label + ": " + o.fmt;
            changed = ImGui::SliderFloat("##v", &o.value, o.min, o.max, f.c_str(),
                                         o.log ? ImGuiSliderFlags_Logarithmic : ImGuiSliderFlags_None);
            break;
        }
        case K::Int: {
            std::string f = o.label + ": " + o.fmt;
            int v = (int)o.value;
            changed = ImGui::SliderInt("##v", &v, (int)o.min, (int)o.max, f.c_str());
            if (changed) o.value = (float)v;
            break;
        }
        case K::Bool: {
            bool b = o.value > 0.5f;
            changed = ImGui::Checkbox(o.label.c_str(), &b);
            if (changed) o.value = b ? 1.f : 0.f;
            break;
        }
        case K::Choice: {
            std::string preview = o.label + ": " + valueText(o);
            if (ImGui::BeginCombo("##c", preview.c_str())) {
                for (size_t i = 0; i < o.choices.size(); i++) {
                    if (ImGui::Selectable(o.choices[i].c_str(), (size_t)o.value == i)) {
                        o.value = (float)i;
                        changed = true;
                    }
                }
                ImGui::EndCombo();
            }
            break;
        }
        case K::Key: {
            bool binding = g_bindingOpt == &o;
            std::string t = o.label + ": " + (binding ? "press a key..." : keyName(o.value));
            if (ImGui::Button(t.c_str(), {w, 0.f})) g_bindingOpt = &o;
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) { // right click clears
                o.value = 0.f;
                changed = true;
            }
            break;
        }
    }
    ImGui::PopID();
    return changed;
}

void drawOptions(Module& m) {
    if (!m.usable() || m.opts.empty()) return;
    float dt = ImGui::GetIO().DeltaTime;
    m.anim = approach(m.anim, m.expanded ? 1.f : 0.f, 18.f, dt);
    if (!m.expanded && m.anim < 0.01f) {
        m.anim = 0.f;
        return;
    }

    float full = (float)m.opts.size() * 31.f + 14.f;
    ImGui::BeginChild(("##opts-" + m.id).c_str(), {0.f, full * m.anim}, false,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0.f, 6.f});
    ImGui::SetCursorPosY(8.f);
    ImGui::Indent(12.f);
    bool changed = false;
    for (auto& o : m.opts) changed |= drawOption(o);
    ImGui::Unindent(12.f);
    ImGui::PopStyleVar();
    ImGui::EndChild();

    if (changed) Registry::get().markDirty();
}

// ---- one module row -----------------------------------------------------------------------------

void drawRow(Module& m, bool filtering, bool match) {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool usable = m.usable();
    const bool hasOpts = usable && !m.opts.empty();

    ImGui::PushID(m.id.c_str());
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImVec2 pMax{p.x + w, p.y + kRow};

    ImGui::InvisibleButton("##row", {w, kRow});
    bool hovered = ImGui::IsItemHovered();
    bool onGear = hasOpts && io.MousePos.x >= pMax.x - 34.f;

    if (usable && ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        if (onGear) {
            m.expanded = !m.expanded;
        } else {
            m.enabled = !m.enabled;
            Registry::get().markDirty();
        }
    }
    if (hasOpts && ImGui::IsItemClicked(ImGuiMouseButton_Right)) m.expanded = !m.expanded;

    m.onAnim = approach(m.onAnim, m.enabled && usable ? 1.f : 0.f, 16.f, io.DeltaTime);
    m.hovAnim = approach(m.hovAnim, hovered && usable ? 1.f : 0.f, 20.f, io.DeltaTime);

    const float dim = (filtering && !match) ? 0.35f : 1.f;
    const float cy = p.y + kRow * 0.5f;

    // Background: soft hover wash, accent wash when ON, accent bar on the left edge.
    dl->AddRectFilled(p, pMax, U({1.f, 1.f, 1.f, 0.05f * m.hovAnim * dim}));
    dl->AddRectFilled(p, pMax, U(acc(0.14f * m.onAnim * dim)));
    if (m.onAnim > 0.01f) dl->AddRectFilled({p.x, p.y + 5.f}, {p.x + 3.f, pMax.y - 5.f}, U(acc(m.onAnim * dim)), 2.f);

    // Status LED with glow
    ImVec2 led{p.x + 18.f, cy};
    if (m.onAnim > 0.01f) {
        dl->AddCircleFilled(led, 7.f, U(acc(0.18f * m.onAnim * dim)));
        dl->AddCircleFilled(led, 3.6f, U(acc(m.onAnim * dim)));
    }
    dl->AddCircle(led, 3.6f, U({0.38f, 0.38f, 0.44f, (1.f - m.onAnim) * dim}), 12, 1.3f);

    // Right side, laid out right-to-left so nothing can overlap the name.
    float right = pMax.x - 10.f;
    if (!usable) {
        ImVec2 ts = ImGui::CalcTextSize("SOON");
        ImVec2 a{right - (ts.x + 12.f), cy - 8.f};
        dl->AddRectFilled(a, {right, cy + 8.f}, U({1.f, 1.f, 1.f, 0.06f * dim}), 8.f);
        dl->AddText({a.x + 6.f, cy - ts.y * 0.5f}, U({0.55f, 0.55f, 0.62f, dim}), "SOON");
        right = a.x - 8.f;
    } else if (hasOpts) {
        drawGear(dl, {pMax.x - 18.f, cy}, m.anim * 1.2f,
                 U({0.62f, 0.62f, 0.69f, (m.expanded || (hovered && onGear) ? 1.f : 0.7f) * dim}));
        right = pMax.x - 34.f;

        for (auto& o : m.opts) {
            if (o.kind == Option::Kind::Bool || o.kind == Option::Kind::Key) continue;
            std::string t = valueText(o);
            ImVec2 ts = ImGui::CalcTextSize(t.c_str());
            float cw = ts.x + 14.f;
            float nameW = ImGui::CalcTextSize(m.name.c_str()).x;
            if (p.x + 34.f + nameW + 10.f + cw <= right) { // only if it fits without touching the name
                ImVec2 a{right - cw, cy - 9.f};
                dl->AddRectFilled(a, {right, cy + 9.f}, U({1.f, 1.f, 1.f, 0.06f * dim}), 9.f);
                dl->AddText({a.x + 7.f, cy - ts.y * 0.5f}, U({0.72f, 0.72f, 0.79f, dim}), t.c_str());
                right = a.x - 8.f;
            }
            break;
        }
    }

    ImVec4 nameCol = usable ? mix({0.66f, 0.66f, 0.71f, 1.f}, {1.f, 1.f, 1.f, 1.f}, m.onAnim) : ImVec4(0.42f, 0.42f, 0.48f, 1.f);
    nameCol.w *= dim;
    dl->PushClipRect({p.x, p.y}, {right, pMax.y}, true);
    dl->AddText({p.x + 34.f + m.onAnim * 2.f, cy - ImGui::GetFontSize() * 0.5f}, U(nameCol), m.name.c_str());
    dl->PopClipRect();

    if (filtering && match) dl->AddRect({p.x + 1.f, p.y + 1.f}, {pMax.x - 1.f, pMax.y - 1.f}, U(acc(1.f)), 3.f, 0, 1.5f);

    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay) && !m.tip.empty()) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {10.f, 8.f});
        if (ImGui::BeginTooltip()) {
            ImGui::PushTextWrapPos(280.f);
            ImGui::TextUnformatted(m.tip.c_str());
            if (!usable) ImGui::TextDisabled("Not implemented yet.");
            else if (m.status == Status::Beta) ImGui::TextDisabled("Beta: implemented, not yet verified in-game.");
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
        ImGui::PopStyleVar();
    }

    ImGui::PopID();
    drawOptions(m);
}

// ---- feature window -----------------------------------------------------------------------------

void drawShadow(size_t idx, float e) {
    auto const& r = g_rect[idx];
    if (!r.valid) return;
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    for (int k = 1; k <= 7; k++) {
        float f = 1.f - k / 8.f;
        bg->AddRectFilled({r.min.x - k * 2.f, r.min.y - k * 1.5f}, {r.max.x + k * 2.f, r.max.y + k * 3.f},
                          IM_COL32(0, 0, 0, (int)(16.f * f * e)), kRound + k * 2.f);
    }
}

void drawWindow(size_t idx, WinDef const& def, ImVec2 home, float e, std::string const& filter) {
    const bool animating = e < 0.999f;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, e);
    if (animating) ImGui::SetNextWindowPos({home.x, home.y - (1.f - e) * 24.f}, ImGuiCond_Always);
    else ImGui::SetNextWindowPos(home, ImGuiCond_Appearing);
    ImGui::SetNextWindowSizeConstraints({kW, 0.f}, {kW, FLT_MAX});

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                             ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNav;
    ImGui::Begin(def.title, nullptr, flags);

    if (!animating) { // remember where the user dragged it
        ImVec2 wp = ImGui::GetWindowPos();
        if (std::fabs(wp.x - winPos[idx][0]) > 0.5f || std::fabs(wp.y - winPos[idx][1]) > 0.5f) {
            winPos[idx] = {wp.x, wp.y};
            Registry::get().markDirty();
        }
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    const bool collapsed = winCollapsed[idx];

    int onCount = 0;
    for (auto& m : Registry::get().all()) {
        if (m->win == def.w && m->usable() && m->enabled) onCount++;
    }

    // Header
    dl->AddRectFilled(p, {p.x + kW, p.y + kHeader}, U({0.092f, 0.092f, 0.118f, 1.f}), kRound,
                      collapsed ? ImDrawFlags_RoundCornersAll : ImDrawFlags_RoundCornersTop);
    dl->AddRectFilledMultiColor({p.x + 4.f, p.y + kHeader - 2.f}, {p.x + kW - 4.f, p.y + kHeader},
                                U(acc(0.95f)), U(acc(0.f)), U(acc(0.f)), U(acc(0.95f)));
    ImVec2 c{p.x + 19.f, p.y + kHeader * 0.5f};
    ImU32 chev = U({0.70f, 0.70f, 0.78f, 1.f});
    if (collapsed) dl->AddTriangleFilled({c.x - 2.5f, c.y - 4.5f}, {c.x - 2.5f, c.y + 4.5f}, {c.x + 3.5f, c.y}, chev);
    else dl->AddTriangleFilled({c.x - 4.5f, c.y - 2.5f}, {c.x + 4.5f, c.y - 2.5f}, {c.x, c.y + 3.5f}, chev);
    boldText(dl, {p.x + 38.f, p.y + (kHeader - ImGui::GetFontSize()) * 0.5f - 1.f}, U({0.96f, 0.96f, 0.98f, 1.f}), def.title);
    if (onCount > 0) {
        std::string t = std::to_string(onCount);
        ImVec2 ts = ImGui::CalcTextSize(t.c_str());
        float pw = std::max(ts.x + 14.f, 22.f);
        ImVec2 a{p.x + kW - 12.f - pw, p.y + kHeader * 0.5f - 9.f};
        dl->AddRectFilled(a, {a.x + pw, a.y + 18.f}, U(acc(0.25f)), 9.f);
        dl->AddText({a.x + (pw - ts.x) * 0.5f, a.y + 9.f - ts.y * 0.5f}, U(acc(1.f)), t.c_str());
    }

    ImGui::InvisibleButton("##collapse", {kHeader, kHeader});
    if (ImGui::IsItemClicked()) {
        winCollapsed[idx] = !collapsed;
        Registry::get().markDirty();
    }
    ImGui::SameLine(0.f, 0.f);
    ImGui::Dummy({kW - kHeader, kHeader}); // non-interactive: dragging the header moves the window

    if (!collapsed) {
        bool filtering = !filter.empty();
        for (int pass = 0; pass < 2; pass++) { // working modules first, planned ones after
            for (auto& m : Registry::get().all()) {
                if (m->win != def.w || !isVisible(*m)) continue;
                if ((pass == 0) != m->usable()) continue;
                bool match = filtering && lower(m->name).find(filter) != std::string::npos;
                drawRow(*m, filtering, match);
            }
        }
        auto& ex = extras()[idx];
        if (!ex.empty()) {
            ImGui::Dummy({0.f, 6.f});
            ImGui::Indent(12.f);
            for (auto& f : ex) f();
            ImGui::Unindent(12.f);
        }
        ImGui::Dummy({0.f, 8.f});
    }

    g_rect[idx] = {ImGui::GetWindowPos(), {ImGui::GetWindowPos().x + ImGui::GetWindowSize().x, ImGui::GetWindowPos().y + ImGui::GetWindowSize().y}, true};
    ImGui::End();
    ImGui::PopStyleVar();
}

// ---- bottom bar: search, accent, menu key, status -------------------------------------------------

void drawBar(ImGuiIO& io, float e) {
    const float h = 52.f;
    size_t beta = 0, planned = 0;
    for (auto& m : Registry::get().all()) (m->usable() ? beta : planned)++;

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, e);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {16.f, 11.f});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {12.f, 0.f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
    ImGui::SetNextWindowPos({0.f, io.DisplaySize.y - h + (1.f - e) * 20.f});
    ImGui::SetNextWindowSize({io.DisplaySize.x, h});
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoNav;
    if (ImGui::Begin("##mh-bar", nullptr, flags)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilledMultiColor({0.f, io.DisplaySize.y - h}, {io.DisplaySize.x, io.DisplaySize.y - h + 2.f},
                                    U(acc(0.9f)), U(acc(0.f)), U(acc(0.f)), U(acc(0.9f)));

        ImGui::SetNextItemWidth(240.f);
        ImGui::InputTextWithHint("##search", "Search hacks...", g_filter, sizeof g_filter);

        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Accent");
        ImGui::SameLine(0.f, 8.f);
        if (ImGui::ColorEdit3("##accent", accent, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {
            Registry::get().markDirty();
        }

        ImGui::SameLine();
        std::string keyLabel = g_bindingMenu ? "Press a key..." : "Menu key: " + keyName((float)menuKey);
        if (ImGui::Button(keyLabel.c_str())) g_bindingMenu = true;

        ImGui::SameLine();
        if (ImGui::Checkbox("Show planned", &showPlanned)) Registry::get().markDirty();

        ImGui::SameLine();
        if (ImGui::Button("Save")) Registry::get().save();
        ImGui::SameLine();
        if (ImGui::Button("Load")) Registry::get().load();
        ImGui::SameLine();
        if (ImGui::Button("Close")) menuOpen = false; // also the only way to close on mobile

        // Status chips on the right
        Cheat lvl = activeLevel();
        ImVec4 col = lvl == Cheat::None ? ImVec4(0.133f, 0.773f, 0.369f, 1.f)
                   : lvl == Cheat::Cosmetic ? ImVec4(0.918f, 0.702f, 0.031f, 1.f)
                   : ImVec4(0.937f, 0.267f, 0.267f, 1.f);
        const char* txt = lvl == Cheat::None ? "Legit" : (lvl == Cheat::Cosmetic ? "Cosmetic mods" : "Cheats active");
        char counts[64];
        std::snprintf(counts, sizeof counts, "%zu working  |  %zu planned", beta, planned);
        float rw = ImGui::CalcTextSize(counts).x + ImGui::CalcTextSize(txt).x + 56.f;
        ImGui::SameLine(std::max(ImGui::GetCursorPosX(), io.DisplaySize.x - rw - 16.f));
        ImVec2 cp = ImGui::GetCursorScreenPos();
        float fh = ImGui::GetFrameHeight();
        dl->AddCircleFilled({cp.x + 5.f, cp.y + fh * 0.5f}, 4.f, U(col));
        ImGui::Dummy({16.f, fh});
        ImGui::SameLine(0.f, 0.f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(col, "%s", txt);
        ImGui::SameLine(0.f, 18.f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", counts);
    }
    ImGui::End();
    ImGui::PopStyleVar(4);
}

// ---- input --------------------------------------------------------------------------------------

bool pressed(Module& m, char const* key, bool repeat = false) {
    auto* o = m.find(key);
    return o && (int)o->value != 0 && ImGui::IsKeyPressed((ImGuiKey)(int)o->value, repeat);
}

bool captureBinding() {
    if (!g_bindingOpt && !g_bindingMenu) return false;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        g_bindingOpt = nullptr;
        g_bindingMenu = false;
        return true;
    }
    for (int k = ImGuiKey_Tab; k <= ImGuiKey_KeypadEqual; k++) { // keyboard keys only
        if (!ImGui::IsKeyPressed((ImGuiKey)k, false)) continue;
        if (g_bindingMenu) menuKey = k; else g_bindingOpt->value = (float)k;
        g_bindingOpt = nullptr;
        g_bindingMenu = false;
        Registry::get().markDirty();
        break;
    }
    return true;
}

// ImGui key events (menu key / F1) plus, on Windows, a direct Tab/F1 check that does not depend on
// ImGui receiving key events. Debounced so both paths firing for one press toggles once.
bool menuTogglePressed() {
    bool p = ImGui::IsKeyPressed((ImGuiKey)menuKey, false) || ImGui::IsKeyPressed(ImGuiKey_F1, false);
#ifdef GEODE_IS_WINDOWS
    static bool prevTab = false, prevF1 = false;
    bool active = GetActiveWindow() != nullptr;
    bool tab = active && (GetAsyncKeyState(VK_TAB) & 0x8000) != 0;
    bool f1 = active && (GetAsyncKeyState(VK_F1) & 0x8000) != 0;
    p = p || (tab && !prevTab) || (f1 && !prevF1);
    prevTab = tab;
    prevF1 = f1;
#endif
    static double last = -1.0;
    double now = ImGui::GetTime();
    if (p && now - last > 0.25) {
        last = now;
        return true;
    }
    return false;
}

void pollInput(ImGuiIO& io) {
    hk = {};
    if (captureBinding()) return;
    if (io.WantTextInput) return;

    if (menuTogglePressed()) menuOpen = !menuOpen;
    if (menuOpen) return;

    for (auto& m : Registry::get().all()) { // modules with a "toggle" key flip from anywhere
        if (pressed(*m, "toggle")) {
            m->enabled = !m->enabled;
            Registry::get().markDirty();
        }
    }

    if (!PlayLayer::get()) return;
    if (MH("quick_restart").enabled && pressed(MH("quick_restart"), "key")) hk.restart = true;
    if (MH("suicide").enabled && pressed(MH("suicide"), "key")) hk.suicide = true;
    if (MH("frame_stepper").enabled &&
        (pressed(MH("frame_stepper"), "step") || pressed(MH("frame_stepper"), "hold", true))) hk.step = true;
    if (MH("startpos_switcher").enabled) {
        if (pressed(MH("startpos_switcher"), "prev")) hk.spPrev = true;
        if (pressed(MH("startpos_switcher"), "next")) hk.spNext = true;
    }
}

// Mouse/touch way in: always on mobile, outside levels on desktop.
void drawOpenButton() {
#ifndef GEODE_IS_MOBILE
    if (PlayLayer::get()) return;
#endif
    ImGui::PushStyleColor(ImGuiCol_Button, acc(0.85f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, acc(1.f));
    ImGui::SetNextWindowPos({10.f, 10.f});
    ImGui::SetNextWindowBgAlpha(0.f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    if (ImGui::Begin("##mh-open", nullptr, flags)) {
        if (ImGui::Button("MH", {44.f, 30.f})) menuOpen = true;
    }
    ImGui::End();
    ImGui::PopStyleColor(2);
}

// ---- per-frame entry ----------------------------------------------------------------------------

void frame() {
    static bool logged = false;
    if (!logged) {
        logged = true;
        log::info("[MH] ImGui draw callback is running");
    }
    ImGuiIO& io = ImGui::GetIO();
    pollInput(io);

    float dur = menuOpen ? kOpenDur : kCloseDur;
    g_phase = clamp01(g_phase + (menuOpen ? 1.f : -1.f) * io.DeltaTime / dur);

    if (g_wasOpen && !menuOpen) Registry::get().save();
    g_wasOpen = menuOpen;
    Registry::get().flushIfDirty();

    ImGui::GetStyle().Alpha = 1.f;
    for (auto& overlay : overlays()) overlay();
    if (g_phase <= 0.001f) {
        drawOpenButton();
        return;
    }
    refreshAccent();

    // Backdrop: vignette that fades in with the menu.
    float a = easeOut(g_phase);
    ImGui::GetBackgroundDrawList()->AddRectFilledMultiColor(
        {0.f, 0.f}, io.DisplaySize,
        IM_COL32(0, 0, 0, (int)(150 * a)), IM_COL32(0, 0, 0, (int)(150 * a)),
        IM_COL32(0, 0, 0, (int)(95 * a)), IM_COL32(0, 0, 0, (int)(95 * a)));

    std::string filter = lower(g_filter);

    std::vector<size_t> vis;
    for (size_t i = 0; i < kWinDefs; i++) {
        for (auto& m : Registry::get().all()) {
            if (m->win == kWins[i].w && isVisible(*m)) { vis.push_back(i); break; }
        }
    }

    int cols = std::max(1, (int)((io.DisplaySize.x - 24.f) / (kW + 12.f)));
    for (size_t k = 0; k < vis.size(); k++) {
        size_t idx = vis[k];
        // Staggered slide-and-fade: window k starts slightly after window k-1 (reverses on close).
        float t = clamp01(g_phase * (1.f + kStagger * (float)vis.size()) - kStagger * (float)k);
        float e = easeOut(t);
        if (e <= 0.002f) continue;

        ImVec2 home{winPos[idx][0], winPos[idx][1]};
        if (home.x < 0.f) {
            home = {14.f + (float)(k % cols) * (kW + 12.f), 18.f + (float)(k / cols) * io.DisplaySize.y * 0.5f};
        }
        drawShadow(idx, e);
        drawWindow(idx, kWins[idx], home, e, filter);
    }

    drawBar(io, easeOut(clamp01(g_phase * 1.4f)));
}

} // namespace

void init() {
    ImGuiCocos::get()
        .setup([] {
            ImGui::GetIO().IniFilename = nullptr; // positions live in config.json
            applyTheme();                         // re-runs when ImGui is recreated (fullscreen toggle)
        })
        .draw([] { frame(); });
}

} // namespace ui
} // namespace mh
