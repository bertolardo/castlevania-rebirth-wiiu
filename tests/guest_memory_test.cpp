#include "guest_memory.h"

#include <cassert>
#include <cstdint>

int main() {
    assert(xl(0x80000000u) == 0);
    assert(xl(0x817FFFFFu) == GUEST_MEM1_SIZE - 1);
    assert(xl(0xC0000000u) == 0);
    assert(xl(0xC17FFFFFu) == GUEST_MEM1_SIZE - 1);

    assert(xl(0x90000000u) == GUEST_MEM1_SIZE);
    assert(xl(0x93FFFFFFu) == GUEST_MEM1_SIZE + GUEST_MEM2_SIZE - 1);
    assert(xl(0xD0000000u) == GUEST_MEM1_SIZE);
    assert(xl(0xD3FFFFFFu) == GUEST_MEM1_SIZE + GUEST_MEM2_SIZE - 1);

    assert(xl(0xE0000000u) == GUEST_MEM1_SIZE + GUEST_MEM2_SIZE);
    assert(xl(0xE000FFFFu) == GUEST_MEMORY_SIZE - 1);
    assert(xl(0x00001000u) == 0x1000u);
    assert(xl(0x10000000u) == GUEST_MEM1_SIZE);
    assert(xl(0x70000000u) == GUEST_INVALID_OFFSET);

    const bool initialized = guest_memory_init();
    assert(initialized);
    if (!initialized) return 1;
    assert(guest_memory_range_valid(0x80000000u, 4));
    assert(!guest_memory_range_valid(0x817FFFFFu, 2));
    assert(guest_memory_range_valid(0x90000000u, 4));
    assert(!guest_memory_range_valid(0x94000000u, 1));

    uint8_t* cached = guest_memory_ptr(0x80001234u, 4);
    uint8_t* uncached = guest_memory_ptr(0xC0001234u, 4);
    assert(cached && uncached && cached == uncached);
    cached[0] = 0x12; cached[1] = 0x34; cached[2] = 0x56; cached[3] = 0x78;
    assert(uncached[0] == 0x12 && uncached[1] == 0x34 &&
           uncached[2] == 0x56 && uncached[3] == 0x78);

    uint8_t* mem2 = guest_memory_ptr(0x90000000u, 1);
    uint8_t* phys2 = guest_memory_ptr(0x10000000u, 1);
    assert(mem2 && mem2 == phys2);
    guest_memory_shutdown();
    return 0;
}
