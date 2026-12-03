#pragma once
#include <Geode/Geode.hpp>

namespace mh {

// One place to fix if the level-ID accessor changes between game versions.
inline int levelIdOf(GJGameLevel* l) { return l ? static_cast<int>(l->m_levelID.value()) : 0; }

void drawHitboxes(PlayLayer* pl);                // Hitboxes.cpp
void updateNoclipTint(PlayLayer* pl, float dt);  // Tint.cpp
void updateCosmetics(PlayLayer* pl, float dt);   // Cosmetics.cpp
cocos2d::ccColor3B velocityColor(PlayerObject* p);
void updateHud(PlayLayer* pl, float dt);         // Hud.cpp
void drawHeatmap(PlayLayer* pl);                 // Heatmap.cpp
void heatmapLogDeath(PlayLayer* pl);
void heatmapFlush();
void updateCursorLock();                         // Cursor.cpp
void releaseCursor();
void privacyTick(float dt);                      // Privacy.cpp
void backupTick(float dt);                       // Backup.cpp
void autoSaveTick(float dt);

// Replay engine (Replay/Replay.cpp)
namespace replay {
bool filterInput(PlayerObject* p, bool down);  // true = swallow this input (playback lockout / click assist deferral)
void onInput(PlayerObject* p, bool down);      // an input was actually applied (records, clickbot, input display)
void onReset(PlayLayer* pl);                   // after PlayLayer::resetLevel
void onTick(PlayLayer* pl);                    // once per physics tick, before player 1 updates
bool injecting();                              // true while the engine itself is pressing/releasing
void updateOverlay(PlayLayer* pl);             // ghost sprite
std::string statusText();
std::string inputText();
} // namespace replay

} // namespace mh
