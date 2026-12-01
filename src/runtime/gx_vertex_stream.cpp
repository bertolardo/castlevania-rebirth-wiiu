#include "gx_vertex_pipeline.h"
#include "gx_vertex_decode.h"
#include <cstdint>

static const uint8_t* gx_index_ptr(const DrawSetup& d, const uint8_t*& p, int type, int arr, GXGuestMemoryResolver resolver, void* user) {
    uint32_t idx;
    if (type == 2) idx = *p++;
    else { idx = (uint32_t)(p[0] << 8 | p[1]); p += 2; }
    uint32_t a = ((d.abase[arr] + idx * d.astride[arr]) & 0x3FFFFFFF) | 0x80000000u;
    return resolver ? resolver(a, user) : nullptr;
}

void gx_decode_vertex(const DrawSetup& d, const uint8_t*& p, RawVtx& v, GXGuestMemoryResolver resolver, void* user) {
    v.pnidx = d.pn_direct ? (*p++ & 63) : d.def_pn;
    for (int i = 0; i < 8; i++) v.texidx[i] = d.tex_direct[i] ? (*p++ & 63) : d.def_tex[i];
    if (d.pt) {
        const uint8_t* q = d.pt >= 2 ? gx_index_ptr(d, p, d.pt, 0, resolver, user) : nullptr;
        const uint8_t*& r = q ? q : p;
        for (int i = 0; i < d.pcnt; i++) v.pos[i] = gx_read_comp(d.pfmt, d.pscale, r);
    }
    if (d.nt) {
        if (d.nt >= 2) {
            const uint8_t* q = gx_index_ptr(d, p, d.nt, 1, resolver, user);
            for (int k = 0; k < d.nn; k++) {
                if (k && d.idx3) q = gx_index_ptr(d, p, d.nt, 1, resolver, user) + k * 3 * d.nsize;
                for (int i = 0; i < 3; i++) v.nrm[3 * k + i] = gx_read_comp(d.nfmt, d.nscale, q);
            }
        } else {
            for (int k = 0; k < d.nn; k++) for (int i = 0; i < 3; i++) v.nrm[3 * k + i] = gx_read_comp(d.nfmt, d.nscale, p);
        }
        v.has_nrm = true;
    }
    for (int k = 0; k < 2; k++) {
        if (!d.ct[k]) continue;
        if (d.ct[k] >= 2) { const uint8_t* q = gx_index_ptr(d, p, d.ct[k], 2 + k, resolver, user); gx_read_color(d.cfmt[k], q, v.col[k]); }
        else gx_read_color(d.cfmt[k], p, v.col[k]);
        v.has_col[k] = true;
    }
    for (int i = 0; i < 8; i++) {
        int t = d.tt[i];
        if (!t) continue;
        const uint8_t* q = t >= 2 ? gx_index_ptr(d, p, t, 4 + i, resolver, user) : nullptr;
        const uint8_t*& r = q ? q : p;
        v.tex[i][0] = gx_read_comp(d.tfmt[i], d.tscale[i], r);
        if (d.tcnt[i]) v.tex[i][1] = gx_read_comp(d.tfmt[i], d.tscale[i], r);
    }
}


