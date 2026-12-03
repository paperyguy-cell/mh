#include "Core/Module.hpp"
#include "Core/State.hpp"
#include <imgui.h>

using namespace geode::prelude;

namespace mh {

Registry& Registry::get() {
    static Registry r;
    return r;
}

Module& Registry::at(std::string_view id) {
    auto it = m_idx.find(std::string(id));
    if (it != m_idx.end()) return *it->second;
    log::error("[MH] unknown module id '{}'", id);
    static Module dummy;
    return dummy;
}

Module& Registry::add(Win w, std::string id, std::string name, Cheat c, std::string tip, std::vector<Option> opts) {
    auto m = std::make_unique<Module>();
    m->id = id;
    m->name = std::move(name);
    m->tip = std::move(tip);
    m->win = w;
    m->cheat = c;
    m->opts = std::move(opts);
    m_idx[id] = m.get();
    m_mods.push_back(std::move(m));
    return *m_mods.back();
}

void Registry::markBeta(std::initializer_list<const char*> ids) {
    for (auto id : ids) at(id).status = Status::Beta;
}

void Registry::build() {
    if (!m_mods.empty()) return;
    using W = Win;
    using C = Cheat;

    auto hud = [](int corner, float scale = 0.5f) {
        return std::vector<Option>{
            optC("corner", "Position", corner, {"Top-Left", "Top-Right", "Bottom-Left", "Bottom-Right", "Custom (drag)"}),
            optF("scale", "Scale", scale, 0.2f, 1.5f),
            optF("opacity", "Opacity", 0.8f, 0.1f, 1.f),
            optF("px", "Custom X", 0.5f, 0.f, 1.f),
            optF("py", "Custom Y", 0.5f, 0.f, 1.f),
        };
    };

    // ===== Bypass =================================================================================
    add(W::Bypass, "fps_bypass", "FPS Bypass", C::Cosmetic, "Unlock the frame rate (60 to 999+). Ctrl+click the slider to type a higher value.", {optI("fps", "Target FPS", 240, 60, 1000)});
    add(W::Bypass, "tps_bypass", "Physics / TPS Bypass", C::Gameplay, "Change the physics tick rate (240 by default).", {optI("tps", "TPS", 240, 60, 2400)});
    add(W::Bypass, "unlock_all", "Unlock All Icons", C::Cosmetic, "Every icon, colour and trail counts as unlocked.");
    add(W::Bypass, "practice_music", "Practice Music Hack", C::Cosmetic, "Play the level soundtrack in practice mode.");
    add(W::Bypass, "auto_safe", "Auto Safe Mode", C::None, "Block stat saving, rewards and percentage saves for any attempt that used a cheat.");
    add(W::Bypass, "force_safe", "Force Safe Mode", C::None, "Never save progress or stats, cheats or not.");
    add(W::Bypass, "anti_crash", "Anti-Crash", C::None, "Guard against corrupted or malicious levels crashing the game.");
    add(W::Bypass, "load_failed", "Load Failed Bypass", C::None, "Bypass failed level / save load checks.");
    add(W::Bypass, "no_transitions", "No Transitions", C::Cosmetic, "Scene transitions take 0 seconds.");
    add(W::Bypass, "pause_countdown", "Pause Countdown", C::None, "Count down before gameplay resumes after unpausing.", {optI("secs", "Seconds", 3, 1, 10)});
    add(W::Bypass, "no_pause_fade", "No Pause Fade", C::Cosmetic, "Remove the fade when opening/closing the pause menu.");
    add(W::Bypass, "lock_cursor", "Lock Cursor", C::None, "Confine the mouse to the game window during gameplay.");
    add(W::Bypass, "instant_restart", "Instant Restart", C::Cosmetic, "Skip the death delay.");
    add(W::Bypass, "retry_delay", "Respawn Delay", C::Cosmetic, "Set how long the game waits after dying.", {optF("secs", "Delay", 0.4f, 0.f, 2.f, "%.2fs")});
    add(W::Bypass, "unlock_main_levels", "Unlock Main Levels", C::None, "Open every main level locally.");
    add(W::Bypass, "unlock_shop", "Unlock Shop Items", C::None, "Treat shop items as purchased locally.");
    add(W::Bypass, "unlock_vaults", "Unlock Vaults", C::None, "Open vault rooms locally.");
    add(W::Bypass, "text_length", "Text Length Bypass", C::None, "Lift text input length limits.");
    add(W::Bypass, "char_filter", "Character Filter Bypass", C::None, "Allow any character in text inputs.");

    // ===== Player =================================================================================
    add(W::Player, "noclip", "Noclip", C::Gameplay, "Survive hazards. Tracks accuracy and deaths.");
    add(W::Player, "noclip_tint", "Noclip Tint", C::Cosmetic, "Flash a red tint while overlapping a lethal hitbox.", {optF("opacity", "Opacity", 0.35f, 0.f, 1.f)});
    add(W::Player, "noclip_limit", "Noclip Death Limit", C::Gameplay, "Die if noclip accuracy drops below the threshold.", {optF("min", "Min accuracy", 95.f, 0.f, 100.f, "%.1f%%")});
    add(W::Player, "speedhack", "Speedhack", C::Gameplay, "Global game speed.", {optF("speed", "Speed", 1.f, 0.01f, 50.f, "%.2fx", true)});
    add(W::Player, "speed_pitch", "Speedhack Audio Pitch", C::Cosmetic, "Scale audio pitch with the speedhack.");
    add(W::Player, "jump_hack", "Jump Hack", C::Gameplay, "Jump in mid-air.");
    add(W::Player, "instant_complete", "Instant Complete", C::Gameplay, "Complete the level immediately (trips Safe Mode).");
    add(W::Player, "no_spikes", "No Spikes", C::Gameplay, "Hazards no longer kill.");
    add(W::Player, "no_solids", "No Solids", C::Gameplay, "Solid blocks no longer kill (you still collide with them).");
    add(W::Player, "suicide", "Suicide Hotkey", C::None, "Kill the player on keypress.", {optK("key", "Key", ImGuiKey_R)});
    add(W::Player, "auto_kill", "Auto Kill", C::None, "Kill the player at a set percentage.", {optF("pct", "Percent", 50.f, 0.f, 100.f, "%.0f%%")});
    add(W::Player, "checkpoint_fix", "Checkpoint Fix", C::Cosmetic, "Fix velocity/rotation/physics state when respawning from practice checkpoints.");
    add(W::Player, "practice_fix", "Practice Bug Fix", C::Cosmetic, "Fix dual-mode and portal state desyncs in practice mode.");
    add(W::Player, "reverse_input", "Reverse Input", C::Gameplay, "Swap Player 1 / Player 2 inputs in dual mode.");
    add(W::Player, "dual_clicks", "Dual Clicks", C::Gameplay, "Both click and Up/W/Space trigger inputs in dual mode.");
    add(W::Player, "auto_clicker", "Auto Clicker", C::Gameplay, "Rapid press/release at a set CPS.", {optI("cps", "CPS", 10, 1, 100)});
    add(W::Player, "frame_stepper", "Frame Stepper", C::Gameplay, "Freeze physics and advance one tick per keypress.", {optK("step", "Step key", ImGuiKey_C), optK("hold", "Hold-step key", ImGuiKey_V)});
    add(W::Player, "startpos_switcher", "StartPos Switcher", C::Gameplay, "Cycle through StartPos objects in a level.", {optK("prev", "Previous key", ImGuiKey_Q), optK("next", "Next key", ImGuiKey_E)});
    add(W::Player, "auto_practice", "Auto Practice Mode", C::Cosmetic, "Enter practice mode automatically when a level starts.");
    add(W::Player, "auto_checkpoints", "Auto Checkpoints", C::Cosmetic, "Place practice checkpoints on a timer.", {optF("secs", "Interval", 2.f, 0.5f, 10.f, "%.1fs")});
    add(W::Player, "hitbox_mult", "Hitbox Multiplier", C::Gameplay, "Scale the player hitbox.", {optF("mult", "Scale", 1.f, 0.1f, 2.f, "%.2fx")});
    add(W::Player, "smart_startpos", "Smart StartPos", C::Gameplay, "Apply the correct gamemode, speed and mirror state at a StartPos.");
    add(W::Player, "ignore_esc", "Ignore Escape", C::None, "Escape no longer pauses.");
    add(W::Player, "confirm_exit", "Confirm Exit", C::None, "Ask before leaving a level.");
    add(W::Player, "pause_on_complete", "Pause During Complete", C::None, "Allow pausing during the completion animation.");
    add(W::Player, "replay_checkpoint", "Replay Last Checkpoint", C::Cosmetic, "Hotkey to respawn from the last checkpoint.", {optK("key", "Key", ImGuiKey_Z)});

    // ===== Visuals ================================================================================
    add(W::Visuals, "hitboxes", "Hitbox Viewer", C::Cosmetic, "Colour-coded hitboxes in levels. Red hazards, blue solids, yellow interactables, orange triggers.",
        {optF("fill", "Fill opacity", 0.15f, 0.f, 1.f), optF("thick", "Outline", 1.f, 0.5f, 4.f), optB("death_only", "Show on death only", false), optB("hide_player", "Hide player sprite", false)});
    add(W::Visuals, "trajectory", "Show Trajectory", C::Cosmetic, "Predicted player path (holding and releasing).", {optI("steps", "Ticks ahead", 120, 60, 300), optF("thick", "Thickness", 1.5f, 0.5f, 4.f)});
    add(W::Visuals, "layout_mode", "Layout Mode", C::Cosmetic, "Strip backgrounds, colours, glow and decoration.");
    add(W::Visuals, "solid_wave", "Solid Wave Trail", C::Cosmetic, "No fading or tapering on the wave trail.");
    add(W::Visuals, "no_wave_pulse", "No Wave Pulse", C::Cosmetic, "Wave trail width ignores the music.");
    add(W::Visuals, "trail_on", "Trail Always On", C::Cosmetic, "Force the motion streak on.");
    add(W::Visuals, "trail_off", "Trail Always Off", C::Cosmetic, "Force the motion streak off.");
    add(W::Visuals, "rgb_icons", "RGB Icons", C::Cosmetic, "Cycle player colours through the spectrum.", {optF("speed", "Speed", 0.5f, 0.05f, 5.f), optB("glow", "Include glow", true)});
    add(W::Visuals, "no_glow", "No Glow", C::Cosmetic, "Disable object and player glow.");
    add(W::Visuals, "no_death_effect", "No Death Effect", C::Cosmetic, "Skip the explosion on death.");
    add(W::Visuals, "no_death_x", "No Death X", C::Cosmetic, "Remove the death marker.");
    add(W::Visuals, "no_respawn_flash", "No Respawn Flash", C::Cosmetic, "Remove the white flash on respawn.");
    add(W::Visuals, "no_portal_particles", "No Portal Particles", C::Cosmetic, "Hide portal particle emitters.");
    add(W::Visuals, "no_orb_pulse", "No Orb / Pad Pulses", C::Cosmetic, "Disable pulse animations on rings and pads.");
    add(W::Visuals, "no_shake", "No Shake Triggers", C::Cosmetic, "Ignore camera shake triggers.");
    add(W::Visuals, "no_hide_trigger", "No Hide Trigger", C::Cosmetic, "Hide Player triggers do nothing.");
    add(W::Visuals, "rotation_hack", "Rotation Hack", C::Cosmetic, "Override the visual rotation of the player sprite.", {optC("mode", "Mode", 0, {"Fixed angle", "Spin speed"}), optF("value", "Value", 0.f, -720.f, 720.f, "%.0f")});
    add(W::Visuals, "no_mirror", "No Mirror Effect", C::Cosmetic, "Ignore mirror portal screen flips.");
    add(W::Visuals, "no_flash", "No Flash Triggers", C::Cosmetic, "Ignore screen flash effects.");
    add(W::Visuals, "no_pulse", "No Pulse Triggers", C::Cosmetic, "Ignore pulse trigger effects.");
    add(W::Visuals, "no_new_best", "No New Best Popup", C::Cosmetic, "Hide the new-best banner.");
    add(W::Visuals, "no_progress_bar", "Hide Progress Bar", C::Cosmetic, "Hide the level progress bar.");
    add(W::Visuals, "no_attempts", "Hide Attempts Label", C::Cosmetic, "Hide the attempt counter in the level.");
    add(W::Visuals, "hide_player", "Hide Player", C::Cosmetic, "Make the player icon invisible.");
    add(W::Visuals, "no_lightning", "No Portal Lightning", C::Cosmetic, "Remove lightning effects on portals.");
    add(W::Visuals, "no_ghost_trail", "No Ghost Trail", C::Cosmetic, "Remove the ghost trail effect.");

    // ===== Labels & HUD ===========================================================================
    add(W::Labels, "lbl_fps", "FPS Counter", C::None, "Current / target FPS.", hud(0));
    add(W::Labels, "lbl_cps", "CPS Counter", C::None, "Clicks per second and total clicks this attempt.", hud(0));
    add(W::Labels, "lbl_attempt", "Attempt Counter", C::None, "Current and total attempts.", hud(0));
    add(W::Labels, "lbl_best", "Best Run", C::None, "Best run this session, e.g. 42% -> 89%.", hud(0));
    add(W::Labels, "lbl_noclip", "Noclip Accuracy", C::None, "Live accuracy and death count.", hud(2));
    add(W::Labels, "lbl_jumps", "Jumps Counter", C::None, "Jumps this attempt.", hud(2));
    add(W::Labels, "lbl_session", "Session Time", C::None, "Time since GD was launched.", hud(3));
    {
        auto o = hud(3);
        o.push_back(optB("h24", "24-hour clock", false));
        add(W::Labels, "lbl_clock", "Real-Time Clock", C::None, "System time.", std::move(o));
    }
    add(W::Labels, "lbl_level", "Level Info", C::None, "Level name, author and ID.", hud(1));
    add(W::Labels, "lbl_progress", "Progress Percentage", C::None, "Level progress with decimals.", hud(1));
    add(W::Labels, "lbl_deaths", "Session Deaths", C::None, "Deaths since launching GD.", hud(2));
    add(W::Labels, "lbl_run_from", "Run From", C::None, "The percentage this run started from.", hud(0));
    add(W::Labels, "lbl_attempt_time", "Attempt Time", C::None, "Time spent in the current attempt.", hud(2));
    add(W::Labels, "hide_labels", "Hide All Labels", C::None, "Master switch: hide every HUD label instantly.", {optK("toggle", "Toggle key", ImGuiKey_H)});
    add(W::Labels, "cheat_indicator", "Cheat Indicator", C::None, "Green: legit. Yellow: cosmetic mods. Red: gameplay cheats used this attempt.", {optI("size", "Dot diameter", 8, 4, 24, "%d px"), optB("text", "Show text badge", true)});

    // ===== Creator ================================================================================
    add(W::Creator, "obj_limit", "Object Limit Bypass", C::None, "Remove the 40,000 / 80,000 object cap.");
    add(W::Creator, "custom_obj_limit", "Custom Object Limit Bypass", C::None, "Remove the 1,000-object limit for custom objects.");
    add(W::Creator, "zoom_limit", "Zoom Limit Bypass", C::None, "Unlimited editor zoom.");
    add(W::Creator, "slider_limit", "Slider Limit Bypass", C::None, "Remove min/max bounds on editor sliders.");
    add(W::Creator, "copy_hack", "Copy Hack", C::None, "Clone any online level without a password.");
    add(W::Creator, "verify_hack", "Verify Hack", C::None, "Upload unverified levels.");
    add(W::Creator, "level_edit", "Level Edit", C::None, "Editor button on any downloaded level.");
    add(W::Creator, "free_scroll", "Free Scroll", C::None, "Remove camera bounds when panning in the editor.");
    add(W::Creator, "smooth_editor_trail", "Smooth Editor Trail", C::Cosmetic, "High-resolution playtest trail in the editor.");
    add(W::Creator, "default_song", "Default Song Bypass", C::None, "Use all main level songs in custom levels.");
    add(W::Creator, "abs_position", "Absolute Position", C::None, "Edit object positions as exact values.");
    add(W::Creator, "abs_scaling", "Absolute Scaling", C::None, "Edit object scale as exact values.");
    add(W::Creator, "colorid_bypass", "Color ID Bypass", C::None, "Allow any colour channel ID.");
    add(W::Creator, "groupid_bypass", "Group ID Bypass", C::None, "Allow any group ID.");
    add(W::Creator, "zorder_bypass", "Z Order Bypass", C::None, "Allow any Z order value.");
    add(W::Creator, "scale_snap", "Scale Snap Bypass", C::None, "Remove scale snapping limits.");
    add(W::Creator, "playtest_zoom", "Playtest Zoom Bypass", C::None, "Zoom freely during playtest.");
    add(W::Creator, "editor_ext", "Editor Extension", C::None, "Extend the editor boundaries.");
    add(W::Creator, "hide_editor_ui", "Hide Editor UI", C::None, "Hide the editor interface for clean playtests and screenshots.", {optK("toggle", "Toggle key", ImGuiKey_F8)});
    add(W::Creator, "hide_preview_line", "Hide Preview Line", C::None, "Hide the grid preview line.");

    // ===== Replay & Recorder ======================================================================
    add(W::Replay, "replay_record", "Record Macro", C::Cosmetic, "Record inputs and per-tick player position (used by Ghost Race). Practice-mode checkpoints trim the recording.", {optC("format", "Save format", 0, {".json"})});
    add(W::Replay, "replay_play", "Play Macro", C::Gameplay, "Play back the loaded macro. Your own clicks are ignored while it plays.");
    add(W::Replay, "replay_append", "Append From Checkpoint", C::Cosmetic, "Resume recording from the current practice checkpoint.");
    add(W::Replay, "clickbot", "Clickbot", C::None, "Click / release sounds synced to macro inputs.", {optF("volume", "Volume", 0.8f, 0.f, 1.f), optF("variation", "Pitch variation", 0.05f, 0.f, 0.3f)});
    add(W::Replay, "video_rec", "Video Recorder", C::Cosmetic, "Render frames straight into FFmpeg at a locked frame rate.",
        {optC("fps", "Output FPS", 0, {"60", "120", "240"}), optI("bitrate", "Bitrate", 30, 2, 200, "%d Mbps"), optC("codec", "Encoder", 0, {"libx264", "h264_nvenc", "h264_amf"}), optB("audio", "Include audio", true)});
    add(W::Replay, "replay_frame_fixes", "Frame Fixes", C::Cosmetic, "Correct physics drift in macros recorded at other tick rates.");
    add(W::Replay, "replay_inputs", "Input Display", C::None, "Show the current input state of both players on screen.", hud(2));
    add(W::Replay, "replay_status", "Replay Status Label", C::None, "Show recording / playback state on screen.", hud(1));
    add(W::Replay, "click_assist", "Macro Click Assist", C::Gameplay, "Load a macro, then play yourself. A click that lands up to N ticks BEFORE the macro click is held and fired on the exact tick. Late clicks cannot be corrected.", {optI("window", "Window", 4, 1, 20, "%d ticks")});

    // ===== Universal ==============================================================================
    add(W::Universal, "low_volume", "Allow Low Volume", C::None, "Let volume sliders go below the normal minimum.");
    add(W::Universal, "fast_alt_tab", "Fast Alt-Tab", C::None, "Skip the slow window-restore when tabbing back.");
    add(W::Universal, "no_menu_music", "No Menu Music", C::None, "Silence menu music.");
    add(W::Universal, "mute_unfocused", "Mute On Unfocus", C::None, "Mute audio when the window loses focus.");
    add(W::Universal, "free_resize", "Free Window Resize", C::None, "Resize the window to any aspect ratio.");
    add(W::Universal, "unfocused_fps", "Unfocused FPS Limit", C::None, "Cap FPS while the window is in the background.", {optI("fps", "FPS", 30, 5, 240)});
    add(W::Universal, "show_cursor", "Always Show Cursor", C::None, "Keep the cursor visible in levels.");
    add(W::Universal, "auto_save", "Auto Save", C::None, "Save the game periodically.", {optI("mins", "Minutes", 5, 1, 60)});
    add(W::Universal, "transparent_lists", "Transparent Lists", C::Cosmetic, "See-through level and menu lists.");
    add(W::Universal, "no_rotation", "No Screen Rotation", C::Cosmetic, "Ignore rotation effects on menus.");


    // ===== Added: Player ==========================================================================
    add(W::Player, "smart_checkpoint", "Smart Auto-Checkpoint", C::Cosmetic, "In practice mode, drop a checkpoint every N units of travel. (Portal-based triggering is planned.)", {optF("gap", "Gap distance", 300.f, 60.f, 2000.f, "%.0f u")});
    add(W::Player, "auto_slowdown", "Auto-Slowdown Zone", C::Gameplay, "Slow the game inside a percentage range, then restore normal speed.", {optF("speed", "Speed", 0.5f, 0.1f, 1.f, "%.2fx"), optF("start", "Start", 0.f, 0.f, 100.f, "%.0f%%"), optF("end", "End", 100.f, 0.f, 100.f, "%.0f%%")});
    add(W::Player, "input_debounce", "Input Debounce Filter", C::Gameplay, "Ignore a second click that arrives within a few milliseconds (worn mouse switches).", {optI("ms", "Window", 8, 1, 50, "%d ms")});
    add(W::Player, "quick_restart", "Quick Restart Hotkey", C::None, "Restart the attempt on keypress.", {optK("key", "Key", ImGuiKey_F5)});

    // ===== Added: 2.2 & Advanced ==================================================================
    add(W::Advanced, "shader_kill", "2.2 Shader Killswitch", C::Cosmetic, "Disable individual 2.2 post-processing shaders without removing level decoration.",
        {optB("chromatic", "Chromatic Aberration", true), optB("glitch", "Glitch", true), optB("pixelate", "Pixelate", true), optB("bulge", "Bulge", true), optB("radial", "Radial Blur", true)});
    add(W::Advanced, "free_camera", "Free Camera & Zoom", C::Cosmetic, "Override the camera zoom and pan. Zooming out can reveal unloaded edges.",
        {optF("zoom", "Zoom", 1.f, 0.2f, 3.f, "%.2fx"), optF("panx", "Pan X", 0.f, -600.f, 600.f, "%.0f"), optF("pany", "Pan Y", 0.f, -600.f, 600.f, "%.0f")});
    add(W::Advanced, "death_heatmap", "Death Heatmap Overlay", C::Cosmetic, "Logs where you die in each level and draws translucent heat dots.",
        {optF("radius", "Dot radius", 18.f, 6.f, 60.f, "%.0f"), optF("opacity", "Opacity", 0.12f, 0.02f, 0.5f)});
    add(W::Advanced, "velocity_trail", "Velocity-Reactive Trail", C::Cosmetic, "Shift player and trail colours from blue (falling) to red (rising) with vertical speed.",
        {optF("sens", "Sensitivity", 1.f, 0.2f, 3.f), optB("hitbox", "Tint player hitbox", true)});
    add(W::Advanced, "click_pulse", "Click-Reactive Pulse", C::Cosmetic, "Flash the player on every click.", {optF("strength", "Strength", 0.6f, 0.1f, 1.f), optF("decay", "Decay", 4.f, 1.f, 12.f)});
    add(W::Advanced, "session_stats", "Session Stats Panel", C::None, "Floating panel with attempts, deaths, best run and time per level.");
    add(W::Advanced, "focus_mode", "Focus Mode", C::Cosmetic, "Dim and hide UI chrome during gameplay.");
    add(W::Advanced, "screenshot_best", "Screenshot On New Best", C::None, "Save an image when you beat your best percentage.");
    add(W::Advanced, "profiles", "Config Profiles", C::None, "Save and switch between named hack setups.");
    add(W::Advanced, "percent_splits", "Percent Splits", C::None, "Track your best time at chosen checkpoints in a level.");

    // ===== Added: Labels ==========================================================================
    add(W::Labels, "input_timing", "Input Timing Bar", C::None, "Bar showing how early or late each click was relative to the nearest hazard or orb.");
    add(W::Labels, "fmod_eq", "FMOD Audio Equalizer", C::None, "16-bar live frequency visualiser from the game's audio.");
    add(W::Labels, "stream_mode", "Stream / Privacy Mode", C::None, "Hide your username and level IDs on screen. Labels are masked as screens open and restore when the screen reloads.");

    // ===== Added: Creator =========================================================================
    add(W::Creator, "group_overlay", "Live Group-ID Overlay", C::None, "Show which group IDs are active while playtesting in the editor.");
    add(W::Creator, "frac_snap", "Fractional Grid Snap", C::None, "Sub-grid steps of 1/3, 1/6 or 1/12 of a grid square.", {optC("div", "Step", 0, {"1/3", "1/6", "1/12"})});
    add(W::Creator, "deco_strip", "One-Click Deco Stripper", C::None, "Adds a button that removes every decoration object in the open editor level. No undo, so back up first.");

    // ===== Added: Replay & Recorder ===============================================================
    add(W::Replay, "ghost_race", "Ghost Race Mode", C::Cosmetic, "Race a ghost player driven by a second macro file.", {optF("opacity", "Ghost opacity", 0.4f, 0.1f, 1.f)});
    add(W::Replay, "humanizer", "Macro Humanizer", C::Gameplay, "Add random timing jitter to macro playback.", {optF("jitter", "Jitter", 2.f, 1.f, 5.f, "%.1f ms")});
    add(W::Replay, "backup_manager", "Auto-Save Backup Manager", C::None, "Copy your save files into a rotating set of backups on a timer.", {optI("mins", "Every", 10, 1, 120, "%d min"), optI("slots", "Backups kept", 10, 2, 50)});

    markBeta({"lbl_fps", "lbl_cps", "lbl_attempt", "lbl_best", "lbl_noclip", "lbl_jumps", "lbl_session", "lbl_clock",
              "lbl_level", "lbl_progress", "lbl_deaths", "lbl_run_from", "lbl_attempt_time", "hide_labels",
              "pause_countdown", "retry_delay", "lock_cursor", "auto_clicker", "auto_practice", "auto_checkpoints",
              "smart_checkpoint", "auto_slowdown", "input_debounce", "quick_restart", "rgb_icons",
              "free_camera", "death_heatmap", "velocity_trail", "click_pulse", "stream_mode", "deco_strip",
              "backup_manager", "mute_unfocused", "unfocused_fps", "auto_save"});

    markBeta({"replay_record", "replay_play", "replay_append", "clickbot", "humanizer", "ghost_race", "click_assist",
              "replay_status", "replay_inputs", "frame_stepper", "startpos_switcher", "solid_wave", "no_wave_pulse",
              "hide_player", "unlock_shop", "text_length", "hide_editor_ui", "session_stats", "profiles"});

    markBeta({"fps_bypass", "unlock_all", "practice_music", "auto_safe", "force_safe", "instant_restart",
              "noclip", "noclip_tint", "noclip_limit", "speedhack", "speed_pitch", "jump_hack", "instant_complete",
              "no_spikes", "no_solids", "suicide", "auto_kill",
              "hitboxes", "no_death_effect", "no_respawn_flash", "no_shake", "cheat_indicator"});

    at("auto_safe").enabled = true;
    at("cheat_indicator").enabled = true;
}

} // namespace mh
