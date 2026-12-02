#pragma once

// Native host-platform diagnostics for the Wii U runtime.
// On CafeOS, messages are sent to the system debug report channel.
void wiiu_platform_init();
void wiiu_platform_log(const char* format, ...);
