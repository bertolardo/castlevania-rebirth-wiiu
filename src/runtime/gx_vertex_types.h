#pragma once

// CPU-side vertex data shared by the GX command interpreter and render backends.
// Keep member order and array dimensions stable: Vtx is uploaded as a packed vertex stream.
struct Vtx {
    float pos[4];
    float c0[4];
    float c1[4];
    float tc[8][3];
};

struct RawVtx {
    float pos[3] = {0, 0, 0};
    float nrm[9] = {0, 0, 1, 0, 0, 0, 0, 0, 0};
    float col[2][4] = {{1, 1, 1, 1}, {1, 1, 1, 1}};
    float tex[8][2] = {{0}};
    int pnidx;
    int texidx[8];
    bool has_nrm = false, has_col[2] = {false, false};
};
