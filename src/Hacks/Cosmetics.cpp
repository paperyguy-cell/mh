// RGB Icons, Velocity-Reactive Trail, Click-Reactive Pulse. Purely visual: it changes colours only,
// never sizes or physics. The game re-applies your icon colours when the attempt restarts.
#include "Core/Module.hpp"
#include "Core/State.hpp"
#include "Hacks/Hacks.hpp"
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace mh {

namespace {

ccColor3B hsv(float h, float s, float v) {
    h -= std::floor(h);
    float hh = h * 6.f;
    int i = static_cast<int>(hh);
    float f = hh - static_cast<float>(i);
    float p = v * (1.f - s), q = v * (1.f - s * f), t = v * (1.f - s * (1.f - f));
    float r = v, g = t, b = p;
    switch (i % 6) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    return ccColor3B{static_cast<GLubyte>(r * 255.f), static_cast<GLubyte>(g * 255.f), static_cast<GLubyte>(b * 255.f)};
}

ccColor3B towardWhite(ccColor3B c, float t) {
    t = std::clamp(t, 0.f, 1.f);
    auto mixc = [t](GLubyte v) { return static_cast<GLubyte>(v + (255 - v) * t); };
    return ccColor3B{mixc(c.r), mixc(c.g), mixc(c.b)};
}

} // namespace

ccColor3B velocityColor(PlayerObject* p) {
    float sens = MH("velocity_trail").opt("sens");
    float v = p ? static_cast<float>(p->m_yVelocity) : 0.f;
    float t = 0.5f + 0.5f * std::tanh(v * 0.09f * sens); // 0 = falling fast, 1 = rising fast
    return hsv(0.66f * (1.f - t), 0.9f, 1.f);            // blue -> red
}

void updateCosmetics(PlayLayer* pl, float dt) {
    auto& rgb = MH("rgb_icons");
    auto& vel = MH("velocity_trail");
    auto& pls = MH("click_pulse");

    if (MH("hide_player").enabled) {
        if (pl->m_player1) pl->m_player1->setVisible(false);
        if (pl->m_player2) pl->m_player2->setVisible(false);
    }

    run.pulse = std::max(0.f, run.pulse - dt * (pls.enabled ? pls.opt("decay") : 4.f));
    if (!rgb.enabled && !vel.enabled && !pls.enabled) return;

    static float hue = 0.f;
    hue += dt * rgb.opt("speed");

    float pulseAmt = pls.enabled ? run.pulse * pls.opt("strength") : 0.f;
    int idx = 0;
    for (PlayerObject* p : {pl->m_player1, pl->m_player2}) {
        int i = idx++;
        if (!p) continue;

        if (vel.enabled || rgb.enabled) {
            ccColor3B c1, c2;
            if (vel.enabled) {
                c1 = velocityColor(p);
                c2 = hsv(0.08f, 0.f, 1.f);
                c2 = ccColor3B{static_cast<GLubyte>(c1.r * 0.6f), static_cast<GLubyte>(c1.g * 0.6f), static_cast<GLubyte>(c1.b * 0.6f)};
            } else {
                c1 = hsv(hue + 0.5f * static_cast<float>(i), 0.85f, 1.f);
                c2 = hsv(hue + 0.5f * static_cast<float>(i) + 0.33f, 0.85f, 1.f);
            }
            c1 = towardWhite(c1, pulseAmt);
            c2 = towardWhite(c2, pulseAmt);
            p->setColor(c1);
            p->setSecondColor(c2);
            if (!rgb.enabled || rgb.optB("glow")) p->enableCustomGlowColor(c1);
            if (p->m_regularTrail) p->m_regularTrail->setColor(c1);
        } else if (pls.enabled) {
            // Pulse on its own: flash the player glow in the accent colour.
            if (pulseAmt > 0.03f) {
                p->enableCustomGlowColor(ccColor3B{static_cast<GLubyte>(accent[0] * 255.f * pulseAmt),
                                                   static_cast<GLubyte>(accent[1] * 255.f * pulseAmt),
                                                   static_cast<GLubyte>(accent[2] * 255.f * pulseAmt)});
            } else {
                p->disableCustomGlowColor();
            }
        }
    }
}

} // namespace mh
