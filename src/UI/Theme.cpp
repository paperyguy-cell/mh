#include "UI/Theme.hpp"
#include "Core/State.hpp"
#include <Geode/Geode.hpp>
#include <filesystem>
#include <imgui.h>

namespace mh::ui {

namespace {
ImVec4 rgb(int r, int g, int b, float a = 1.f) { return {r / 255.f, g / 255.f, b / 255.f, a}; }

// Uses a font that ships with the OS instead of bundling one (system fonts can be loaded but not
// redistributed). For a cross-platform release bundle an OFL font such as Inter in resources/.
void loadFont() {
    ImGuiIO& io = ImGui::GetIO();
#ifdef GEODE_IS_WINDOWS
    const char* path = "C:/Windows/Fonts/segoeui.ttf";
    std::error_code ec;
    if (std::filesystem::exists(path, ec)) {
        if (ImFont* f = io.Fonts->AddFontFromFileTTF(path, 15.f)) io.FontDefault = f;
    }
#endif
}
} // namespace

void applyTheme() {
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();

    s.WindowRounding = 9.f;
    s.ChildRounding = 6.f;
    s.FrameRounding = 5.f;
    s.GrabRounding = 4.f;
    s.PopupRounding = 7.f;
    s.ScrollbarRounding = 4.f;
    s.WindowBorderSize = 1.f;
    s.PopupBorderSize = 1.f;
    s.ChildBorderSize = 0.f;
    s.FrameBorderSize = 0.f;
    s.WindowPadding = {0.f, 0.f};
    s.FramePadding = {9.f, 5.f};
    s.ItemSpacing = {0.f, 0.f};
    s.ItemInnerSpacing = {8.f, 0.f};
    s.GrabMinSize = 11.f;
    s.ScrollbarSize = 8.f;
    s.WindowTitleAlign = {0.5f, 0.5f};

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text]            = rgb(238, 238, 244);
    c[ImGuiCol_TextDisabled]    = rgb(136, 136, 150);
    c[ImGuiCol_WindowBg]        = rgb(15, 15, 19, 0.95f);
    c[ImGuiCol_ChildBg]         = rgb(11, 11, 14);
    c[ImGuiCol_PopupBg]         = rgb(20, 20, 26, 0.98f);
    c[ImGuiCol_Border]          = rgb(44, 44, 54);
    c[ImGuiCol_FrameBg]         = rgb(27, 27, 34);
    c[ImGuiCol_FrameBgHovered]  = rgb(36, 36, 45);
    c[ImGuiCol_FrameBgActive]   = rgb(44, 44, 55);
    c[ImGuiCol_Button]          = rgb(30, 30, 38);
    c[ImGuiCol_ButtonHovered]   = rgb(42, 42, 54);
    c[ImGuiCol_ScrollbarBg]     = rgb(0, 0, 0, 0.f);
    c[ImGuiCol_ScrollbarGrab]   = rgb(62, 62, 74);
    c[ImGuiCol_Separator]       = rgb(44, 44, 54);

    loadFont();
    refreshAccent();
}

void refreshAccent() {
    ImVec4* c = ImGui::GetStyle().Colors;
    ImVec4 a(accent[0], accent[1], accent[2], 1.f);
    ImVec4 dark(accent[0] * 0.8f, accent[1] * 0.8f, accent[2] * 0.8f, 1.f);
    ImVec4 soft(accent[0], accent[1], accent[2], 0.35f);

    c[ImGuiCol_SliderGrab]       = a;
    c[ImGuiCol_SliderGrabActive] = dark;
    c[ImGuiCol_CheckMark]        = a;
    c[ImGuiCol_ButtonActive]     = dark;
    c[ImGuiCol_Header]           = soft;
    c[ImGuiCol_HeaderHovered]    = ImVec4(accent[0], accent[1], accent[2], 0.5f);
    c[ImGuiCol_HeaderActive]     = dark;
    c[ImGuiCol_TextSelectedBg]   = soft;
}

} // namespace mh::ui
