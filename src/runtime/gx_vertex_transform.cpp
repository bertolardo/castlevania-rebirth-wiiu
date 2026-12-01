#include "gx_vertex_pipeline.h"
#include "gx_vertex_types.h"
#include <algorithm>
#include <cmath>
#include <cstring>

static inline float gx_bits_to_float(uint32_t bits) {
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

void gx_transform_vertex(const RawVtx& r, const DrawSetup& d, const uint32_t* xm, Vtx& o) {
    const uint32_t m = static_cast<uint32_t>(r.pnidx) * 4;
    float mv[12];
    for (int i = 0; i < 12; i++) mv[i] = gx_bits_to_float(xm[m + i]);
    float p[3];
    for (int i = 0; i < 3; i++) p[i] = mv[4 * i] * r.pos[0] + mv[4 * i + 1] * r.pos[1] + mv[4 * i + 2] * r.pos[2] + mv[4 * i + 3];
    // normal
    float n[3] = {0, 0, 1};
    if (r.has_nrm) {
        uint32_t nb = 0x400 + (r.pnidx & 31) * 3;
        for (int i = 0; i < 3; i++) n[i] = gx_bits_to_float(xm[nb + 3 * i]) * r.nrm[0] + gx_bits_to_float(xm[nb + 3 * i + 1]) * r.nrm[1] + gx_bits_to_float(xm[nb + 3 * i + 2]) * r.nrm[2];
        float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l > 0) { float inv = 1.f / l; n[0] *= inv; n[1] *= inv; n[2] *= inv; }
    }
    // projection
    const float* P = d.P;
    float X, Y, Z, W;
    if (!d.ortho) { X = P[0] * p[0] + P[1] * p[2]; Y = P[2] * p[1] + P[3] * p[2]; Z = P[4] * p[2] + P[5]; W = -p[2]; }
    else { X = P[0] * p[0] + P[1]; Y = P[2] * p[1] + P[3]; Z = P[4] * p[2] + P[5]; W = 1; }
    // viewport mapping into normalized backend clip coordinates
    o.pos[0] = d.vx0 * W + d.vx1 * X;
    o.pos[1] = d.vy0 * W + d.vy1 * Y;
    o.pos[2] = d.vz0 * W + d.vz1 * Z;
    o.pos[3] = W;
    // colors
    for (int k = 0; k < 2; k++) {
        float* out = k == 0 ? o.c0 : o.c1;
        if (k >= d.ncol) { out[0] = out[1] = out[2] = out[3] = 0; continue; }
        const float* vc = r.col[k];
        gx_light_channel(d.ch[k][0], d.lights, false, p, n, vc, out);
        gx_light_channel(d.ch[k][1], d.lights, true, p, n, vc, out);
    }
    // texgen
    for (int i = 0; i < 8; i++) {
        float* t = o.tc[i];
        if (i >= d.ntg) { t[0] = r.tex[i][0]; t[1] = r.tex[i][1]; t[2] = 1; continue; }
        uint32_t info = d.tginfo[i];
        bool stq = (info >> 1) & 1, abc1 = (info >> 2) & 1;
        int type = (info >> 4) & 7, src = (info >> 7) & 31;
        float in[4] = {0, 0, 1, 1};
        if (src == 0) { in[0] = r.pos[0]; in[1] = r.pos[1]; in[2] = r.pos[2]; }
        else if (src == 1) { in[0] = r.nrm[0]; in[1] = r.nrm[1]; in[2] = r.nrm[2]; }
        else if (src == 2) { in[0] = r.col[0][0]; in[1] = r.col[0][1]; in[2] = r.col[0][2]; }
        else if (src == 3) { in[0] = r.nrm[3]; in[1] = r.nrm[4]; in[2] = r.nrm[5]; }
        else if (src == 4) { in[0] = r.nrm[6]; in[1] = r.nrm[7]; in[2] = r.nrm[8]; }
        else if (src >= 5 && src <= 12) { in[0] = r.tex[src - 5][0]; in[1] = r.tex[src - 5][1]; in[2] = 1; }
        if (!abc1) in[2] = 1;
        float s, tt, q = 1;
        if (type == 0) {
            const uint32_t* mb = xm + r.texidx[i] * 4;
            s = gx_bits_to_float(mb[0]) * in[0] + gx_bits_to_float(mb[1]) * in[1] + gx_bits_to_float(mb[2]) * in[2] + gx_bits_to_float(mb[3]) * in[3];
            tt = gx_bits_to_float(mb[4]) * in[0] + gx_bits_to_float(mb[5]) * in[1] + gx_bits_to_float(mb[6]) * in[2] + gx_bits_to_float(mb[7]) * in[3];
            if (stq) q = gx_bits_to_float(mb[8]) * in[0] + gx_bits_to_float(mb[9]) * in[1] + gx_bits_to_float(mb[10]) * in[2] + gx_bits_to_float(mb[11]) * in[3];
        } else if (type == 2 || type == 3) {
            const float* c = type == 2 ? o.c0 : o.c1;
            s = c[0]; tt = c[1];
        } else {   // emboss: reuse source coordinates
            int es = (info >> 12) & 7;
            s = o.tc[es][0]; tt = o.tc[es][1]; q = o.tc[es][2];
        }
        if (d.dual && type == 0) {
            uint32_t pinfo = d.pinfo[i];
            const uint32_t* pb = xm + 0x500 + (pinfo & 63) * 4;
            float v0 = s, v1 = tt, v2 = q;
            if ((pinfo >> 8) & 1) { float l = std::sqrt(v0 * v0 + v1 * v1 + v2 * v2); if (l > 0) { v0 /= l; v1 /= l; v2 /= l; } }
            s = gx_bits_to_float(pb[0]) * v0 + gx_bits_to_float(pb[1]) * v1 + gx_bits_to_float(pb[2]) * v2 + gx_bits_to_float(pb[3]);
            tt = gx_bits_to_float(pb[4]) * v0 + gx_bits_to_float(pb[5]) * v1 + gx_bits_to_float(pb[6]) * v2 + gx_bits_to_float(pb[7]);
            q = gx_bits_to_float(pb[8]) * v0 + gx_bits_to_float(pb[9]) * v1 + gx_bits_to_float(pb[10]) * v2 + gx_bits_to_float(pb[11]);
        }
        t[0] = s; t[1] = tt; t[2] = q;
    }
}
