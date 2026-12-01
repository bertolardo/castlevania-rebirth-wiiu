#include "gx_vertex_pipeline.h"
#include <cstdint>
#include <cstring>

static inline float gx_bits_to_float_setup(uint32_t bits) {
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
static inline float gx_xff(const uint32_t* xf_mem, const uint32_t* xf_reg, uint32_t addr) {
    return gx_bits_to_float_setup(addr < 0x1000 ? xf_mem[addr] : xf_reg[addr - 0x1000]);
}
static inline void gx_col_u32(uint32_t value, float* output) {
    output[0] = (value >> 24) / 255.f;
    output[1] = ((value >> 16) & 255) / 255.f;
    output[2] = ((value >> 8) & 255) / 255.f;
    output[3] = (value & 255) / 255.f;
}

void gx_setup_vertex_pipeline(DrawSetup& d, const uint32_t* cp, const uint32_t* xf_mem, const uint32_t* xf_reg, int vat, int efb_width, int efb_height) {
    const uint32_t lo = cp[0x50], hi = cp[0x60];
    const uint32_t A = cp[0x70 + vat], B = cp[0x80 + vat], C = cp[0x90 + vat];
    uint32_t mA = cp[0x30], mB = cp[0x40];
    d.def_pn = mA & 63;
    for (int i = 0; i < 4; i++) d.def_tex[i] = (mA >> (6 + 6 * i)) & 63;
    for (int i = 0; i < 4; i++) d.def_tex[4 + i] = (mB >> (6 * i)) & 63;
    d.pn_direct = lo & 1;
    for (int i = 0; i < 8; i++) d.tex_direct[i] = lo & (2 << i);
    for (int i = 0; i < 16; i++) { d.abase[i] = cp[0xA0 + i]; d.astride[i] = cp[0xB0 + i] & 0xFF; }
    d.pt = (lo >> 9) & 3; d.pcnt = (A & 1) ? 3 : 2; d.pfmt = (A >> 1) & 7; d.pscale = 1.0f / (float)(1 << ((A >> 4) & 31));
    d.nt = (lo >> 11) & 3; d.nfmt = (A >> 10) & 7; d.nn = ((A >> 9) & 1) ? 3 : 1; d.idx3 = (A >> 31) & 1;
    d.nscale = 1.0f / (float)(1 << (d.nfmt == 1 ? 6 : d.nfmt == 3 ? 14 : 0));
    d.nsize = d.nfmt == 4 ? 4 : d.nfmt >= 2 ? 2 : 1;
    for (int k = 0; k < 2; k++) { d.ct[k] = (lo >> (13 + 2 * k)) & 3; d.cfmt[k] = (A >> (14 + 4 * k)) & 7; }
    const int tcnt[8] = {(int)((A >> 21) & 1), (int)(B & 1), (int)((B >> 9) & 1), (int)((B >> 18) & 1), (int)((B >> 27) & 1),
                         (int)((C >> 5) & 1), (int)((C >> 14) & 1), (int)((C >> 23) & 1)};
    const int tfmt[8] = {(int)((A >> 22) & 7), (int)((B >> 1) & 7), (int)((B >> 10) & 7), (int)((B >> 19) & 7), (int)((B >> 28) & 7),
                         (int)((C >> 6) & 7), (int)((C >> 15) & 7), (int)((C >> 24) & 7)};
    const int tfrac[8] = {(int)((A >> 25) & 31), (int)((B >> 4) & 31), (int)((B >> 13) & 31), (int)((B >> 22) & 31), (int)(C & 31),
                          (int)((C >> 9) & 31), (int)((C >> 18) & 31), (int)((C >> 27) & 31)};
    for (int i = 0; i < 8; i++) { d.tt[i] = (hi >> (2 * i)) & 3; d.tcnt[i] = tcnt[i]; d.tfmt[i] = tfmt[i]; d.tscale[i] = 1.0f / (float)(1 << tfrac[i]); }
    // projection / viewport
    for (int i = 0; i < 6; i++) d.P[i] = gx_xff(xf_mem, xf_reg, 0x1020 + i);
    d.ortho = xf_reg[0x26] != 0;
    float wd = gx_xff(xf_mem, xf_reg, 0x101A), ht = gx_xff(xf_mem, xf_reg, 0x101B), zr = gx_xff(xf_mem, xf_reg, 0x101C), xo = gx_xff(xf_mem, xf_reg, 0x101D), yo = gx_xff(xf_mem, xf_reg, 0x101E), fz = gx_xff(xf_mem, xf_reg, 0x101F);
    const float S = 16777216.f;
    d.vx0 = (xo - 342.f) / (efb_width / 2.f) - 1.f; d.vx1 = wd / (efb_width / 2.f);
    d.vy0 = 1.f - (yo - 342.f) / (efb_height / 2.f); d.vy1 = -(ht / (efb_height / 2.f));
    d.vz0 = 2.f * fz / S - 1.f; d.vz1 = 2.f * zr / S;
    d.ncol = xf_reg[0x09] & 3;
    d.ntg = xf_reg[0x3F] & 15;
    d.dual = xf_reg[0x12] & 1;
    for (int i = 0; i < 8; i++) { d.tginfo[i] = xf_reg[0x40 + i]; d.pinfo[i] = xf_reg[0x50 + i]; }
    // lighting
    bool any_light = false;
    for (int c = 0; c < 2; c++) for (int al = 0; al < 2; al++) {
        uint32_t ctrl = xf_reg[(al ? 0x10 : 0x0E) + c];
        ChanP& cp = d.ch[c][al];
        cp.mat_vtx = ctrl & 1; cp.light = ctrl & 2; cp.amb_vtx = ctrl & 0x40;
        gx_col_u32(xf_reg[0x0C + c], cp.mat);
        gx_col_u32(xf_reg[0x0A + c], cp.amb);
        uint32_t mask = ((ctrl >> 2) & 15) | (((ctrl >> 11) & 15) << 4);
        cp.dfn = (ctrl >> 7) & 3; cp.attn = (ctrl >> 9) & 1; cp.spot = (ctrl >> 10) & 1;
        cp.nl = 0;
        if (cp.light) for (int l = 0; l < 8; l++) if (mask & (1 << l)) { cp.li[cp.nl++] = (uint8_t)l; any_light = true; }
    }
    if (any_light) for (int l = 0; l < 8; l++) {
        uint32_t base = 0x600 + l * 16;
        LightP& L = d.lights[l];
        gx_col_u32(xf_mem[base + 3], L.col);
        L.a0 = gx_xff(xf_mem, xf_reg, base + 4); L.a1 = gx_xff(xf_mem, xf_reg, base + 5); L.a2 = gx_xff(xf_mem, xf_reg, base + 6);
        L.k0 = gx_xff(xf_mem, xf_reg, base + 7); L.k1 = gx_xff(xf_mem, xf_reg, base + 8); L.k2 = gx_xff(xf_mem, xf_reg, base + 9);
        for (int i = 0; i < 3; i++) { L.lp[i] = gx_xff(xf_mem, xf_reg, base + 10 + i); L.ld[i] = gx_xff(xf_mem, xf_reg, base + 13 + i); }
    }
}

