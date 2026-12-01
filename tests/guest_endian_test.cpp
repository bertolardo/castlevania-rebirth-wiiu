#include "ppc.h"

#include <cassert>
#include <cstdint>
#include <cstring>

static void check16() {
    const uint8_t guestBytes[2] = {0x12, 0x34};
    uint16_t raw = 0;
    std::memcpy(&raw, guestBytes, sizeof(raw));
    assert(guest_be16_to_host(raw) == 0x1234u);

    const uint16_t encoded = host_to_guest_be16(0xABCDu);
    uint8_t written[2]{};
    std::memcpy(written, &encoded, sizeof(encoded));
    assert(written[0] == 0xAB && written[1] == 0xCD);
}

static void check32() {
    const uint8_t guestBytes[4] = {0x12, 0x34, 0x56, 0x78};
    uint32_t raw = 0;
    std::memcpy(&raw, guestBytes, sizeof(raw));
    assert(guest_be32_to_host(raw) == 0x12345678u);

    const uint32_t encoded = host_to_guest_be32(0x89ABCDEFu);
    uint8_t written[4]{};
    std::memcpy(written, &encoded, sizeof(encoded));
    const uint8_t expected[4] = {0x89, 0xAB, 0xCD, 0xEF};
    assert(std::memcmp(written, expected, sizeof(expected)) == 0);
}

static void check64() {
    const uint8_t guestBytes[8] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF};
    uint64_t raw = 0;
    std::memcpy(&raw, guestBytes, sizeof(raw));
    assert(guest_be64_to_host(raw) == 0x0123456789ABCDEFull);

    const uint64_t encoded = host_to_guest_be64(0xFEDCBA9876543210ull);
    uint8_t written[8]{};
    std::memcpy(written, &encoded, sizeof(encoded));
    const uint8_t expected[8] = {0xFE, 0xDC, 0xBA, 0x98, 0x76, 0x54, 0x32, 0x10};
    assert(std::memcmp(written, expected, sizeof(expected)) == 0);
}

int main() {
    check16();
    check32();
    check64();
    return 0;
}
