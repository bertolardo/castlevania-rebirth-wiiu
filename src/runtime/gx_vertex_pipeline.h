#pragma once
#include <cstdint>
#include "gx_vertex_types.h"

// Renderer-neutral description of the GX vertex pipeline.
// These structures contain decoded CP/XF state only; no graphics API types.
struct LightP { float col[4]; float a0, a1, a2, k0, k1, k2; float lp[3], ld[3]; };
struct ChanP {
    bool light, mat_vtx, amb_vtx, attn, spot;
    int dfn, nl;
    uint8_t li[8];
    float mat[4], amb[4];
};
struct DrawSetup {
    // vertex format
    bool pn_direct; bool tex_direct[8];
    int pt, pcnt, pfmt; float pscale;
    int nt, nfmt, nn; bool idx3; float nscale; int nsize;
    int ct[2], cfmt[2];
    int tt[8], tcnt[8], tfmt[8]; float tscale[8];
    int def_pn, def_tex[8];
    uint32_t abase[16], astride[16];
    // transform
    float P[6]; bool ortho;
    float vx0, vx1, vy0, vy1, vz0, vz1;   // clip-space viewport mapping
    int ncol, ntg; bool dual;
    uint32_t tginfo[8], pinfo[8];
    ChanP ch[2][2];   // [channel][0 = color, 1 = alpha]
    LightP lights[8];
};

// Apply GX channel lighting using an explicit light table.
void gx_light_channel(const ChanP& channel, const LightP lights[8], bool alpha,
                      const float* vertex_position, const float* normal,
                      const float* vertex_color, float* output);

// Transform one decoded GX vertex using explicit XF memory and draw state.
// This function is independent of the graphics API/backend.
void gx_transform_vertex(const RawVtx& vertex, const DrawSetup& setup,
                         const uint32_t* xf_memory, Vtx& output);

// Unpack CP/XF register state into the renderer-neutral per-draw vertex setup.
void gx_setup_vertex_pipeline(DrawSetup& setup, const uint32_t* cp,
                              const uint32_t* xf_memory, const uint32_t* xf_registers,
                              int vat, int efb_width, int efb_height);

// Resolve an indexed GX attribute address into readable guest-memory bytes.
// A platform backend supplies its own address-to-pointer mapping.
using GXGuestMemoryResolver = const uint8_t* (*)(uint32_t guest_address, void* user);
void gx_decode_vertex(const DrawSetup& setup, const uint8_t*& stream, RawVtx& vertex,
                      GXGuestMemoryResolver resolver, void* user);
