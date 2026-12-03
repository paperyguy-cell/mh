// Solid Wave Trail and No Wave Pulse.
#include "Core/Module.hpp"
#include <Geode/modify/HardStreak.hpp>

using namespace geode::prelude;
using namespace mh;

class $modify(MHStreak, HardStreak) {
    void updateStroke(float dt) {
        if (MH("solid_wave").enabled) m_isSolid = true;
        if (MH("no_wave_pulse").enabled) m_pulseSize = 1.f;
        HardStreak::updateStroke(dt);
    }
};
