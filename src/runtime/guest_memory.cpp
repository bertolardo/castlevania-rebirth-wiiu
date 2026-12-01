#include "guest_memory.h"

#include <cstdlib>
#include <cstring>

#if defined(__WIIU__)
#include <coreinit/memdefaultheap.h>
#endif

uint8_t* g_guest_memory = nullptr;

bool guest_memory_init() {
    if (g_guest_memory)
        return true;

#if defined(__WIIU__)
    g_guest_memory = static_cast<uint8_t*>(
        MEMAllocFromDefaultHeapEx(GUEST_MEMORY_SIZE, 0x100));
#else
    g_guest_memory = static_cast<uint8_t*>(std::calloc(1, GUEST_MEMORY_SIZE));
#endif
    if (!g_guest_memory)
        return false;

    std::memset(g_guest_memory, 0, GUEST_MEMORY_SIZE);
    return true;
}

void guest_memory_shutdown() {
    if (!g_guest_memory)
        return;
#if defined(__WIIU__)
    MEMFreeToDefaultHeap(g_guest_memory);
#else
    std::free(g_guest_memory);
#endif
    g_guest_memory = nullptr;
}

bool guest_memory_range_valid(uint32_t guest_address, size_t size) {
    const uint32_t offset = xl(guest_address);
    if (offset == GUEST_INVALID_OFFSET || offset >= GUEST_MEMORY_SIZE)
        return false;
    if (size == 0)
        return true;

    size_t region_remaining = 0;
    uint32_t address = guest_address;
    if ((address & 0xE0000000u) == 0xC0000000u)
        address -= 0x40000000u;

    if ((address >= GUEST_MEM1_BASE && address - GUEST_MEM1_BASE < GUEST_MEM1_SIZE) ||
        address < GUEST_MEM1_SIZE) {
        region_remaining = GUEST_MEM1_SIZE - offset;
    } else if ((address >= GUEST_MEM2_BASE && address - GUEST_MEM2_BASE < GUEST_MEM2_SIZE) ||
               (address >= 0x10000000u && address - 0x10000000u < GUEST_MEM2_SIZE)) {
        region_remaining = GUEST_MEM2_SIZE - (offset - GUEST_MEM1_SIZE);
    } else if (address >= GUEST_L1_BASE && address - GUEST_L1_BASE < GUEST_L1_SIZE) {
        region_remaining = GUEST_L1_SIZE - (offset - GUEST_MEM1_SIZE - GUEST_MEM2_SIZE);
    }
    return size <= region_remaining;
}

uint8_t* guest_memory_ptr(uint32_t guest_address, size_t size) {
    if (!g_guest_memory || !guest_memory_range_valid(guest_address, size))
        return nullptr;
    return g_guest_memory + xl(guest_address);
}
