#include "gx_vertex_decode.h"
#include "gx_vertex_pipeline.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>

static_assert(std::is_standard_layout<Vtx>::value, "Vtx must remain a standard-layout upload structure");
static_assert(sizeof(Vtx) == 36 * sizeof(float), "Vtx upload layout changed unexpectedly");
static_assert(std::is_standard_layout<DrawSetup>::value, "DrawSetup must remain renderer-neutral data");

static bool near(float a, float b);

static uint32_t float_bits(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static void test_renderer_neutral_transform() {
    DrawSetup setup{};
    setup.ortho = true;
    setup.P[0] = 1.0f;
    setup.P[2] = 1.0f;
    setup.P[4] = 1.0f;
    setup.vx1 = setup.vy1 = setup.vz1 = 1.0f;
    uint32_t xf[0x1000] = {};
    for (int row = 0; row < 3; ++row)
        xf[row * 4 + row] = float_bits(1.0f);

    RawVtx input{};
    input.pos[0] = 2.0f;
    input.pos[1] = 3.0f;
    input.pos[2] = 4.0f;
    input.tex[0][0] = 0.25f;
    input.tex[0][1] = 0.75f;

    Vtx output{};
    gx_transform_vertex(input, setup, xf, output);
    assert(near(output.pos[0], 2.0f));
    assert(near(output.pos[1], 3.0f));
    assert(near(output.pos[2], 4.0f));
    assert(near(output.pos[3], 1.0f));
    assert(near(output.tc[0][0], 0.25f));
    assert(near(output.tc[0][1], 0.75f));
    assert(near(output.tc[0][2], 1.0f));
}

static bool near(float a, float b) { return std::fabs(a - b) < 0.0001f; }

struct GuestMemoryFixture {
    uint32_t expected_address;
    const uint8_t* bytes;
};

static const uint8_t* test_guest_resolver(uint32_t address, void* user) {
    const GuestMemoryFixture* fixture = static_cast<const GuestMemoryFixture*>(user);
    return address == fixture->expected_address ? fixture->bytes : nullptr;
}

static void test_renderer_neutral_vertex_stream() {
    DrawSetup setup{};
    setup.pt = 1;
    setup.pcnt = 3;
    setup.pfmt = 0;
    setup.pscale = 1.0f;
    const uint8_t direct_stream[] = {1, 2, 3};
    const uint8_t* direct_cursor = direct_stream;
    RawVtx direct_vertex{};
    gx_decode_vertex(setup, direct_cursor, direct_vertex, nullptr, nullptr);
    assert(direct_cursor == direct_stream + 3);
    assert(near(direct_vertex.pos[0], 1) && near(direct_vertex.pos[1], 2) && near(direct_vertex.pos[2], 3));

    setup.pt = 2;
    setup.abase[0] = 0;
    setup.astride[0] = 3;
    const uint8_t indexed_stream[] = {0};
    const uint8_t indexed_data[] = {4, 5, 6};
    const uint8_t* indexed_cursor = indexed_stream;
    RawVtx indexed_vertex{};
    GuestMemoryFixture fixture{0x80000000u, indexed_data};
    gx_decode_vertex(setup, indexed_cursor, indexed_vertex, test_guest_resolver, &fixture);
    assert(indexed_cursor == indexed_stream + 1);
    assert(near(indexed_vertex.pos[0], 4) && near(indexed_vertex.pos[1], 5) && near(indexed_vertex.pos[2], 6));
}

static void test_renderer_neutral_setup() {
    DrawSetup setup{};
    uint32_t cp_registers[256] = {};
    uint32_t xf_memory[0x1000] = {};
    uint32_t xf_registers[0x100] = {};
    cp_registers[0x50] = 1u | (1u << 9);
    cp_registers[0x70] = 1u;
    xf_registers[0x09] = 1u;
    xf_registers[0x3F] = 2u;
    xf_registers[0x12] = 1u;
    gx_setup_vertex_pipeline(setup, cp_registers, xf_memory, xf_registers, 0, 640, 528);
    assert(setup.pn_direct);
    assert(setup.pt == 1 && setup.pcnt == 3);
    assert(setup.ncol == 1 && setup.ntg == 2 && setup.dual);
}

static void test_renderer_neutral_lighting() {
    ChanP channel{};
    LightP lights[8]{};
    const float position[3] = {0, 0, 0};
    const float normal[3] = {0, 0, 1};
    const float vertex_color[4] = {1, 1, 1, 1};
    float output[4] = {};

    channel.light = true;
    channel.dfn = 0;
    channel.nl = 1;
    channel.li[0] = 0;
    for (int i = 0; i < 4; ++i) {
        channel.mat[i] = 0.8f;
        channel.amb[i] = 0.2f;
        lights[0].col[i] = 0.25f;
    }
    lights[0].lp[2] = 1.0f;

    gx_light_channel(channel, lights, false, position, normal, vertex_color, output);
    assert(near(output[0], 0.36f) && near(output[1], 0.36f) && near(output[2], 0.36f));
    gx_light_channel(channel, lights, true, position, normal, vertex_color, output);
    assert(near(output[3], 0.36f));
}

int main() {
    test_renderer_neutral_vertex_stream();
    test_renderer_neutral_setup();
    test_renderer_neutral_lighting();
    test_renderer_neutral_transform();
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
        float c[4];
        const uint8_t rgb565[] = {0xF8, 0x00};
        const uint8_t* p = rgb565;
        gx_read_color(0, p, c);
        assert(near(c[0], 1) && near(c[1], 0) && near(c[2], 0) && near(c[3], 1));
        assert(p == rgb565 + 2);
    }
    {
        float c[4];
        const uint8_t rgb8[] = {255, 128, 0};
        const uint8_t* p = rgb8;
        gx_read_color(1, p, c);
        assert(near(c[0], 1) && near(c[1], 128.f / 255.f) && near(c[2], 0) && near(c[3], 1));
        assert(p == rgb8 + 3);
    }
    {
        float c[4];
        const uint8_t rgbx8[] = {255, 128, 0, 17};
        const uint8_t* p = rgbx8;
        gx_read_color(2, p, c);
        assert(near(c[0], 1) && near(c[1], 128.f / 255.f) && near(c[2], 0) && near(c[3], 1));
        assert(p == rgbx8 + 4);
    }
    {
        float c[4];
        const uint8_t rgba4[] = {0xF0, 0x0F};
        const uint8_t* p = rgba4;
        gx_read_color(3, p, c);
        assert(near(c[0], 1) && near(c[1], 0) && near(c[2], 0) && near(c[3], 1));
        assert(p == rgba4 + 2);
    }
    {
        float c[4];
        const uint8_t rgba6[] = {0xFF, 0xFF, 0xFF};
        const uint8_t* p = rgba6;
        gx_read_color(4, p, c);
        assert(near(c[0], 1) && near(c[1], 1) && near(c[2], 1) && near(c[3], 1));
        assert(p == rgba6 + 3);
    }
    {
        float c[4];
        const uint8_t rgba8[] = {0, 64, 128, 255};
        const uint8_t* p = rgba8;
        gx_read_color(5, p, c);
        assert(near(c[0], 0) && near(c[1], 64.f / 255.f) && near(c[2], 128.f / 255.f) && near(c[3], 1));
        assert(p == rgba8 + 4);
    }
    return 0;
}
