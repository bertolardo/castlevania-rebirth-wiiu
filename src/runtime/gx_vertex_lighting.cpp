#include "gx_vertex_pipeline.h"
#include <algorithm>
#include <cmath>

void gx_light_channel(const ChanP& cp, const LightP lights[8], bool alpha, const float* vpos, const float* n, const float* vcol, float* out) {
    const float* mat = cp.mat_vtx ? vcol : cp.mat;
    if (!cp.light) {        // lighting disabled
        if (alpha) out[3] = mat[3]; else { out[0] = mat[0]; out[1] = mat[1]; out[2] = mat[2]; }
        return;
    }
    const float* amb = cp.amb_vtx ? vcol : cp.amb;
    float lit[4] = {amb[0], amb[1], amb[2], amb[3]};
    for (int j = 0; j < cp.nl; j++) {
        const LightP& Lp = lights[cp.li[j]];
        float L[3] = {Lp.lp[0] - vpos[0], Lp.lp[1] - vpos[1], Lp.lp[2] - vpos[2]};
        float dist2 = L[0] * L[0] + L[1] * L[1] + L[2] * L[2], dist = std::sqrt(dist2);
        if (dist > 0) { float inv = 1.f / dist; L[0] *= inv; L[1] *= inv; L[2] *= inv; }
        float ndl = n[0] * L[0] + n[1] * L[1] + n[2] * L[2];
        float diff = cp.dfn == 0 ? 1.f : cp.dfn == 1 ? ndl : std::max(ndl, 0.f);
        float att = 1.f;
        if (cp.attn) {
            if (cp.spot) {
                // GXInitLightDir stores the direction negated, so the hardware's spot cosine is
                // dot(vertex->light, stored dir) with no further sign flip
                float cs = std::max(0.f, L[0] * Lp.ld[0] + L[1] * Lp.ld[1] + L[2] * Lp.ld[2]);
                float num = std::max(0.f, Lp.a0 + Lp.a1 * cs + Lp.a2 * cs * cs);
                float den = Lp.k0 + Lp.k1 * dist + Lp.k2 * dist2;
                att = den != 0 ? num / den : 0;
            } else {   // specular
                float ndh = n[0] * Lp.ld[0] + n[1] * Lp.ld[1] + n[2] * Lp.ld[2];
                float s = ndl > 0 ? std::max(0.f, ndh) : 0.f;
                float num = std::max(0.f, Lp.a0 + Lp.a1 * s + Lp.a2 * s * s);
                float den = Lp.k0 + Lp.k1 * s + Lp.k2 * s * s;
                att = den != 0 ? num / den : 0;
            }
        }
        float f = diff * att;
        for (int i = 0; i < 4; i++) lit[i] += f * Lp.col[i];
    }
    for (int i = 0; i < 4; i++) lit[i] = std::min(1.f, std::max(0.f, lit[i]));
    if (alpha) out[3] = mat[3] * lit[3];
    else for (int i = 0; i < 3; i++) out[i] = mat[i] * lit[i];
}
