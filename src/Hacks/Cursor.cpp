// Lock Cursor: confine the mouse to the game window during gameplay (Windows).
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"

#ifdef GEODE_IS_WINDOWS
#include <Windows.h>
#endif

using namespace geode::prelude;

namespace mh {

#ifdef GEODE_IS_WINDOWS

namespace { bool g_locked = false; }

void releaseCursor() {
    if (g_locked) {
        ClipCursor(nullptr);
        g_locked = false;
    }
}

void updateCursorLock() {
    HWND hwnd = GetActiveWindow(); // null when the game window is not focused
    bool want = MH("lock_cursor").enabled && !menuOpen && !run.paused && hwnd != nullptr;
    if (!want) {
        releaseCursor();
        return;
    }
    RECT client;
    GetClientRect(hwnd, &client);
    POINT tl{client.left, client.top}, br{client.right, client.bottom};
    ClientToScreen(hwnd, &tl);
    ClientToScreen(hwnd, &br);
    RECT clip{tl.x, tl.y, br.x, br.y};
    ClipCursor(&clip);
    g_locked = true;
}

#else

void releaseCursor() {}
void updateCursorLock() {}

#endif

} // namespace mh
