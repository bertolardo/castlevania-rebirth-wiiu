#pragma once
#include <cstdint>

// Decode one GX vertex component from the big-endian vertex stream.
// The pointer advances by the number of bytes consumed.
float gx_read_comp(int format, float scale, const uint8_t*& data);

// Decode one GX color attribute into normalized RGBA float components.
// The pointer advances by the number of bytes consumed.
void gx_read_color(int format, const uint8_t*& data, float rgba[4]);
