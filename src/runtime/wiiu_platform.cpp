#include "wiiu_platform.h"

#include <cstdarg>
#include <cstdio>

#if defined(__WIIU__)
#include <coreinit/debug.h>

namespace {
FILE* g_bootLog = nullptr;

void write_boot_file(const char* message) {
    if (!g_bootLog)
        return;
    std::fprintf(g_bootLog, "%s\n", message);
    std::fflush(g_bootLog);
}
} // namespace
#endif

void wiiu_platform_init() {
#if defined(__WIIU__)
    // Keep a retrievable copy on the title's writable save volume, while also
    // sending messages to CafeOS's native debug-report channel.
    g_bootLog = std::fopen("fs:/vol/save/8000000B/cvboot.log", "w");
    if (g_bootLog)
        std::setvbuf(g_bootLog, nullptr, _IOLBF, 1024);

    OSReport("\n[Castlevania ReBirth] CafeOS runtime starting\n");
    OSReport("[Castlevania ReBirth] boot log file: %s\n",
             g_bootLog ? "opened" : "could not open");
    write_boot_file("[Castlevania ReBirth] CafeOS runtime starting");
    if (!g_bootLog)
        OSReport("[Castlevania ReBirth] Check save-volume access for cvboot.log\n");
#else
    std::fprintf(stderr, "[Castlevania ReBirth] host runtime starting\n");
#endif
}

void wiiu_platform_log(const char* format, ...) {
    char message[512];

    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof(message), format, args);
    va_end(args);

#if defined(__WIIU__)
    OSReport("[Castlevania ReBirth] %s\n", message);
    write_boot_file(message);
#else
    std::fprintf(stderr, "[Castlevania ReBirth] %s\n", message);
#endif
}
