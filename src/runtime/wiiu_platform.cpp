#include "wiiu_platform.h"

#include <cstdarg>
#include <cstdio>

#if defined(__WIIU__)
#include <coreinit/debug.h>
#endif

void wiiu_platform_init() {
#if defined(__WIIU__)
    OSReport("\n[Castlevania ReBirth] CafeOS runtime starting\n");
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
#else
    std::fprintf(stderr, "[Castlevania ReBirth] %s\n", message);
#endif
}
