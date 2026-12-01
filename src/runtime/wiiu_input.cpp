#include "wiiu_input.h"

#if defined(__WIIU__)
#include "hostinput.h"
#include "config.h"
#include <vpad/input.h>
#include <whb/proc.h>
#include <cstdlib>

HostInput g_host_input{};

namespace {
bool g_vpad_ready = false;

float deadzone(float v) {
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    const float magnitude = v < 0.0f ? -v : v;
    constexpr float threshold = 0.12f;
    if (magnitude <= threshold)
        return 0.0f;
    const float scaled = (magnitude - threshold) / (1.0f - threshold);
    return v < 0.0f ? -scaled : scaled;
}

void map_button(uint32_t hold, VPADButtons button, uint32_t logical, uint32_t& out) {
    if (hold & static_cast<uint32_t>(button))
        out |= logical;
}
} // namespace

void wiiu_input_init() {
    if (g_vpad_ready)
        return;
    // Start ProcUI before the game enters its main loop; VPADRead is available
    // after CafeOS process startup, while VPADInit is deprecated.
    WHBProcInit();
    g_vpad_ready = true;
}

void wiiu_input_poll() {
    if (g_vpad_ready && !WHBProcIsRunning())
        std::exit(0);
    if (!g_vpad_ready)
        wiiu_input_init();

    VPADStatus sample{};
    VPADReadError error = VPAD_READ_SUCCESS;
    const int32_t count = VPADRead(VPAD_CHAN_0, &sample, 1, &error);
    if (count <= 0) {
        // A missing sample is not a release event; preserve the last valid state.
        // An unplugged/invalid GamePad, however, must release every held control.
        if (error == VPAD_READ_INVALID_CONTROLLER)
            g_host_input = HostInput{};
        return;
    }

    HostInput next{};
    const uint32_t hold = sample.hold;

    map_button(hold, VPAD_BUTTON_UP, IN_UP, next.buttons);
    map_button(hold, VPAD_BUTTON_DOWN, IN_DOWN, next.buttons);
    map_button(hold, VPAD_BUTTON_LEFT, IN_LEFT, next.buttons);
    map_button(hold, VPAD_BUTTON_RIGHT, IN_RIGHT, next.buttons);

    // Keep the SDL backend's logical Xbox layout: bottom/right/left/top.
    // On the Wii U GamePad those physical positions are B/A/Y/X respectively.
    if (hold & VPAD_BUTTON_B) next.buttons |= g_cfg.swap_ab_xy ? IN_EAST : IN_SOUTH;
    if (hold & VPAD_BUTTON_A) next.buttons |= g_cfg.swap_ab_xy ? IN_SOUTH : IN_EAST;
    if (hold & VPAD_BUTTON_Y) next.buttons |= g_cfg.swap_ab_xy ? IN_NORTH : IN_WEST;
    if (hold & VPAD_BUTTON_X) next.buttons |= g_cfg.swap_ab_xy ? IN_WEST : IN_NORTH;

    map_button(hold, VPAD_BUTTON_L, IN_L1, next.buttons);
    map_button(hold, VPAD_BUTTON_R, IN_R1, next.buttons);
    map_button(hold, VPAD_BUTTON_ZL, IN_L2, next.buttons);
    map_button(hold, VPAD_BUTTON_ZR, IN_R2, next.buttons);
    map_button(hold, VPAD_BUTTON_PLUS, IN_START, next.buttons);
    map_button(hold, VPAD_BUTTON_MINUS, IN_BACK, next.buttons);
    map_button(hold, VPAD_BUTTON_HOME, IN_GUIDE, next.buttons);
    map_button(hold, VPAD_BUTTON_STICK_R, IN_TURBO, next.buttons);

    next.lx = deadzone(sample.leftStick.x);
    next.ly = deadzone(sample.leftStick.y);
    next.rx = deadzone(sample.rightStick.x);
    next.ry = deadzone(sample.rightStick.y);
    next.lt = (hold & VPAD_BUTTON_ZL) ? 1.0f : 0.0f;
    next.rt = (hold & VPAD_BUTTON_ZR) ? 1.0f : 0.0f;
    g_host_input = next;
}

void wiiu_input_shutdown() {
    if (!g_vpad_ready)
        return;
    // VPADShutdown is deprecated and a no-op on current CafeOS versions.
    g_vpad_ready = false;
    WHBProcShutdown();
    g_host_input = HostInput{};
}

#else

void wiiu_input_init() {}
void wiiu_input_poll() {}
void wiiu_input_shutdown() {}

#endif
