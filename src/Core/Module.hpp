#pragma once
#include <Geode/Geode.hpp>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mh {

// Green = None, Yellow = Cosmetic (Safe Mode still valid), Red = Gameplay (trips Auto Safe Mode)
enum class Cheat : uint8_t { None = 0, Cosmetic = 1, Gameplay = 2 };
enum class Win : uint8_t { Bypass, Player, Visuals, Labels, Creator, Replay, Universal, Advanced, COUNT };
inline constexpr size_t kWinCount = static_cast<size_t>(Win::COUNT);

// Planned = listed on the roadmap, not implemented (hidden unless "Show planned" is on).
// Beta    = implemented, not yet verified in-game.
// Ready   = implemented and verified.
enum class Status : uint8_t { Planned, Beta, Ready };

struct Option {
    enum class Kind : uint8_t { Float, Int, Bool, Choice, Key };
    std::string key, label;
    Kind kind = Kind::Float;
    float value = 0.f, min = 0.f, max = 1.f; // Choice: index. Key: ImGuiKey (0 = unbound)
    std::string fmt = "%.2f";
    bool log = false;
    std::vector<std::string> choices;
};

inline Option optF(std::string key, std::string label, float v, float lo, float hi, std::string fmt = "%.2f", bool log = false) {
    Option o; o.key = std::move(key); o.label = std::move(label); o.kind = Option::Kind::Float;
    o.value = v; o.min = lo; o.max = hi; o.fmt = std::move(fmt); o.log = log; return o;
}
inline Option optI(std::string key, std::string label, int v, int lo, int hi, std::string fmt = "%d") {
    Option o; o.key = std::move(key); o.label = std::move(label); o.kind = Option::Kind::Int;
    o.value = (float)v; o.min = (float)lo; o.max = (float)hi; o.fmt = std::move(fmt); return o;
}
inline Option optB(std::string key, std::string label, bool v) {
    Option o; o.key = std::move(key); o.label = std::move(label); o.kind = Option::Kind::Bool;
    o.value = v ? 1.f : 0.f; return o;
}
inline Option optC(std::string key, std::string label, int idx, std::vector<std::string> choices) {
    Option o; o.key = std::move(key); o.label = std::move(label); o.kind = Option::Kind::Choice;
    o.value = (float)idx; o.choices = std::move(choices); return o;
}
inline Option optK(std::string key, std::string label, int imguiKey) {
    Option o; o.key = std::move(key); o.label = std::move(label); o.kind = Option::Kind::Key;
    o.value = (float)imguiKey; return o;
}

struct Module {
    std::string id, name, tip;
    Win win{};
    Cheat cheat = Cheat::None;
    Status status = Status::Planned;
    bool enabled = false;
    std::vector<Option> opts;

    // UI-only animation state
    bool expanded = false;
    float anim = 0.f, onAnim = 0.f, hovAnim = 0.f;

    bool usable() const { return status != Status::Planned; }
    Option* find(std::string_view k) {
        for (auto& o : opts) if (o.key == k) return &o;
        return nullptr;
    }
    float opt(std::string_view k) { auto o = find(k); return o ? o->value : 0.f; }
    int  optI(std::string_view k) { return (int)opt(k); }
    bool optB(std::string_view k) { return opt(k) > 0.5f; }
};

class Registry {
public:
    static Registry& get();

    Module& at(std::string_view id);
    std::vector<std::unique_ptr<Module>>& all() { return m_mods; }

    void build();
    void load();
    void save();
    void markDirty() { m_dirty = true; }
    void flushIfDirty();

private:
    Module& add(Win w, std::string id, std::string name, Cheat c, std::string tip, std::vector<Option> opts = {});
    void markBeta(std::initializer_list<const char*> ids);

    std::vector<std::unique_ptr<Module>> m_mods;
    std::unordered_map<std::string, Module*> m_idx;
    bool m_dirty = false;
    double m_lastSave = 0.0;
};

} // namespace mh

#define MH(id) ([]() -> ::mh::Module& { static ::mh::Module& m_ = ::mh::Registry::get().at(id); return m_; }())
