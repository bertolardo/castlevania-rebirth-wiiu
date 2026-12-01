#include "gx_vertex_decode.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>

static bool near(float a, float b) { return std::fabs(a - b) < 0.0001f; }

int main() {
    {
        const uint8_t bytes[] = {7, 0xFE, 0x02, 0x00, 0xFF, 0xFF, 0x3F, 0x80, 0x00, 0x00};
        const uint8_t* p = bytes;
        assert(near(gx_read_comp(0, 2.0f, p), 14.0f)); assert(p == bytes + 1);
        assert(near(gx_read_comp(1, 1.0f, p), -2.0f)); assert(p == bytes + 2);
        assert(near(gx_read_comp(2, 1.0f, p), 512.0f)); assert(p == bytes + 4);
        assert(near(gx_read_comp(3, 1.0f, p), -1.0f)); assert(p == bytes + 6);
        assert(near(gx_read_comp(4, 1.0f, p), 1.0f)); assert(p == bytes + 10);
    }
    {
        const uint8_t rgb565[] = {0xF8, 0x00};
        const uint8_t* p = rgb565; float c[4];
        gx_read_color(0, p, c);
        assert(near(c[0], 1) && near(c[1], 0) && near(c[2], 0) && near(c[3], 1));
        assert(p == rgb565 + 2);
    }
    {
        const uint8_t rgba8[] = {0, 64, 128, 255};
        const uint8_t* p = rgba8; float c[4];
        gx_read_color(5, p, c);
        assert(near(c[0], 0) && near(c[1], 64.f / 255.f) && near(c[2], 128.f / 255.f) && near(c[3], 1));
        assert(p == rgba8 + 4);
    }
    return 0;
}
