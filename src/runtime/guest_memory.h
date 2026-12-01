#pragma once
#include <cstddef>
#include <cstdint>

// Emulated Wii address-space regions, packed into one contiguous host allocation.
constexpr uint32_t GUEST_MEM1_BASE = 0x80000000u;
constexpr uint32_t GUEST_MEM1_SIZE = 0x01800000u; // 24 MiB
constexpr uint32_t GUEST_MEM2_BASE = 0x90000000u;
constexpr uint32_t GUEST_MEM2_SIZE = 0x04000000u; // 64 MiB
constexpr uint32_t GUEST_L1_BASE = 0xE0000000u;
constexpr uint32_t GUEST_L1_SIZE = 0x00010000u;   // locked L1 cache
constexpr uint32_t GUEST_MEMORY_SIZE = GUEST_MEM1_SIZE + GUEST_MEM2_SIZE + GUEST_L1_SIZE;
constexpr uint32_t GUEST_INVALID_OFFSET = 0xFFFFFFFFu;

extern uint8_t* g_guest_memory;
#define MEM (g_guest_memory)

// Convert cached, uncached and physical aliases into offsets in the packed store.
// 0xC.../0xD... are uncached mirrors of 0x8.../0x9... respectively.
static inline uint32_t xl(uint32_t address) {
    if ((address & 0xE0000000u) == 0xC0000000u)
        address -= 0x40000000u;

    if (address >= GUEST_MEM1_BASE && address - GUEST_MEM1_BASE < GUEST_MEM1_SIZE)
        return address - GUEST_MEM1_BASE;
    if (address >= GUEST_MEM2_BASE && address - GUEST_MEM2_BASE < GUEST_MEM2_SIZE)
        return GUEST_MEM1_SIZE + (address - GUEST_MEM2_BASE);
    if (address >= GUEST_L1_BASE && address - GUEST_L1_BASE < GUEST_L1_SIZE)
        return GUEST_MEM1_SIZE + GUEST_MEM2_SIZE + (address - GUEST_L1_BASE);

    // Physical aliases used by DMA/cache paths.
    if (address < GUEST_MEM1_SIZE)
        return address;
    if (address >= 0x10000000u && address - 0x10000000u < GUEST_MEM2_SIZE)
        return GUEST_MEM1_SIZE + (address - 0x10000000u);

    return GUEST_INVALID_OFFSET;
}

bool guest_memory_init();
void guest_memory_shutdown();
bool guest_memory_range_valid(uint32_t guest_address, size_t size);
uint8_t* guest_memory_ptr(uint32_t guest_address, size_t size = 1);
