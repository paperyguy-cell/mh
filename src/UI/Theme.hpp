#pragma once

namespace mh::ui {

// Full "Mega Hack Dark" style. Called from ImGuiCocos setup (it re-runs after fullscreen toggles).
void applyTheme();

// Re-applies only the accent-dependent colours. Cheap; called every drawn frame.
void refreshAccent();

} // namespace mh::ui
