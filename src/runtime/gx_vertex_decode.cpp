#include "gx_vertex_decode.h"
#include <cstring>

float gx_read_comp(int fmt, float scale, const uint8_t*& p) {
    switch (fmt) {
        case 0: return *p++ * scale;
        case 1: return (int8_t)*p++ * scale;
        case 2: { uint16_t v = (uint16_t)(p[0] << 8 | p[1]); p += 2; return v * scale; }
        case 3: { int16_t v = (int16_t)(p[0] << 8 | p[1]); p += 2; return v * scale; }
        default: {
            uint32_t bits = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
            p += 4;
            float value;
            std::memcpy(&value, &bits, sizeof(value));
            return value;
        }
    }
}

void gx_read_color(int fmt, const uint8_t*& p, float* o) {
    uint32_t v;
    switch (fmt) {
        case 0: v = p[0] << 8 | p[1]; p += 2; o[0] = ((v >> 11) & 31) / 31.f; o[1] = ((v >> 5) & 63) / 63.f; o[2] = (v & 31) / 31.f; o[3] = 1; break;
        case 1: o[0] = p[0] / 255.f; o[1] = p[1] / 255.f; o[2] = p[2] / 255.f; o[3] = 1; p += 3; break;
        case 2: o[0] = p[0] / 255.f; o[1] = p[1] / 255.f; o[2] = p[2] / 255.f; o[3] = 1; p += 4; break;
        case 3: v = p[0] << 8 | p[1]; p += 2; o[0] = ((v >> 12) & 15) / 15.f; o[1] = ((v >> 8) & 15) / 15.f; o[2] = ((v >> 4) & 15) / 15.f; o[3] = (v & 15) / 15.f; break;
        case 4: v = p[0] << 16 | p[1] << 8 | p[2]; p += 3; o[0] = ((v >> 18) & 63) / 63.f; o[1] = ((v >> 12) & 63) / 63.f; o[2] = ((v >> 6) & 63) / 63.f; o[3] = (v & 63) / 63.f; break;
        default: o[0] = p[0] / 255.f; o[1] = p[1] / 255.f; o[2] = p[2] / 255.f; o[3] = p[3] / 255.f; p += 4; break;
    }
}
