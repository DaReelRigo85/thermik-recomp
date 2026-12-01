#ifndef PW64_EU_SPLITSCREEN_H
#define PW64_EU_SPLITSCREEN_H

#include <cstdint>

namespace pw64::splitscreen {

// Whether 2-player split-screen (Hang Glider PoC) is enabled.
// Controlled by the RecompFrontend General tab or PW64_SPLIT=1.
bool is_enabled();
void set_enabled(bool enabled);

// Reads input for controller_num (0 = P1, 1 = P2) when split-screen is active.
// Supports 2 SDL gamepads automatically (Pad 0 -> P1, Pad 1 -> P2) plus
// keyboard fallback (Arrows/X/C/Z/Enter -> P1, WASD/Space/Shift/Tab -> P2)
// so single-machine testing works even with 0 or 1 gamepad connected.
bool get_input(int controller_num, uint16_t* buttons, float* x, float* y);

}  // namespace pw64::splitscreen

#endif  // PW64_EU_SPLITSCREEN_H
