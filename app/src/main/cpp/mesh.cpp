#include "mesh.h"
#include <algorithm>

namespace ew {

void MeshData::computeBounds() {
    if (v.empty()) { bmin = bmax = {0, 0, 0}; return; }
    bmin = bmax = {v[0].px, v[0].py, v[0].pz};
    for (const Vtx& x : v) {
        vec3 p(x.px, x.py, x.pz);
        bmin = vmin(bmin, p);
        bmax = vmax(bmax, p);
    }
}

void MeshData::append(const MeshData& o) {
    uint32_t base = (uint32_t)v.size();
    v.insert(v.end(), o.v.begin(), o.v.end());
    idx.reserve(idx.size() + o.idx.size());
    for (uint32_t i : o.idx) idx.push_back(base + i);
}

void MeshBuilder::setXf(const mat4& m) {
    M = m;
    mat4 inv = inverse(m);
    // normal matrix = transpose(inverse(M)) (3x3)
    mat4 n;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) n.at(r, c) = inv.at(c, r);
    n.m[12] = n.m[13] = n.m[14] = 0;
    N = n;
}

uint32_t MeshBuilder::vert(const vec3& p, const vec3& n) {
    vec3 wp = M.point(p);
    vec3 wn = normalize(N.dir(n));
    md.v.push_back({wp.x, wp.y, wp.z, wn.x, wn.y, wn.z});
    return (uint32_t)md.v.size() - 1;
}

static inline vec3 vp(const Vtx& v) { return {v.px, v.py, v.pz}; }
static inline vec3 vn(const Vtx& v) { return {v.nx, v.ny, v.nz}; }

void MeshBuilder::tri(uint32_t a, uint32_t b, uint32_t c) {
    // orientation check against vertex normals (robust winding)
    vec3 pa = vp(md.v[a]), pb = vp(md.v[b]), pc = vp(md.v[c]);
    vec3 g = cross(pb - pa, pc - pa);
    vec3 n = vn(md.v[a]) + vn(md.v[b]) + vn(md.v[c]);
    if (dot(g, n) < 0) std::swap(b, c);
    md.idx.push_back(a);
    md.idx.push_back(b);
    md.idx.push_back(c);
}

void MeshBuilder::quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    tri(a, b, c);
    tri(a, c, d);
}

// flat quad with explicit normal (local space)
static void flatQuad(MeshBuilder& B, vec3 a, vec3 b, vec3 c, vec3 d, vec3 n) {
    uint32_t i0 = B.vert(a, n), i1 = B.vert(b, n), i2 = B.vert(c, n), i3 = B.vert(d, n);
    B.quad(i0, i1, i2, i3);
}

void MeshBuilder::box(const vec3& c, const vec3& h) {
    struct F { vec3 n, u, v; };
    const F faces[6] = {
        {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}},
    };
    for (const F& f : faces) {
        vec3 hn = f.n * h, hu = f.u * h, hv = f.v * h;
        vec3 o = c + hn;
        flatQuad(*this, o - hu - hv, o + hu - hv, o + hu + hv, o - hu + hv, f.n);
    }
}

static std::vector<float> roundSamples(float h, float r, int seg) {
    std::vector<float> s;
    for (int k = 0; k <= seg; ++k) s.push_back(-(h - r) - r * std::cos(k * (PI * 0.5f) / seg));
    for (int k = 0; k <= seg; ++k) s.push_back((h - r) + r * std::sin(k * (PI * 0.5f) / seg));
    return s;
}

void MeshBuilder::roundedBox(const vec3& c, const vec3& h, float r, int seg) {
    r = std::min(r, std::min(h.x, std::min(h.y, h.z)) * 0.98f);
    if (r <= 1e-5f) { box(c, h); return; }
    struct F { vec3 n, u, v; int ui, vi, ni; };
    const F faces[6] = {
        {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 1, 2, 0}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}, 2, 1, 0},
        {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}, 2, 0, 1}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}, 0, 2, 1},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}, 0, 1, 2}, {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}, 1, 0, 2},
    };
    vec3 in = h - vec3(r, r, r);
    for (const F& f : faces) {
        std::vector<float> su = roundSamples(h[f.ui], r, seg);
        std::vector<float> sv = roundSamples(h[f.vi], r, seg);
        int nu = (int)su.size(), nv = (int)sv.size();
        uint32_t base = (uint32_t)md.v.size();
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nu; ++i) {
                vec3 p = f.n * h[f.ni] + f.u * su[i] + f.v * sv[j];
                vec3 q(clampf(p.x, -in.x, in.x), clampf(p.y, -in.y, in.y), clampf(p.z, -in.z, in.z));
                vec3 d = p - q;
                float dl = length(d);
                vec3 n = dl > 1e-9f ? d / dl : f.n;
                vert(c + q + n * r, n);
            }
        for (int j = 0; j + 1 < nv; ++j)
            for (int i = 0; i + 1 < nu; ++i) {
                uint32_t a = base + j * nu + i, b = a + 1, cc = a + nu + 1, d = a + nu;
                quad(a, b, cc, d);
            }
    }
}

static inline vec3 ringP(float r, float a, float y) { return {r * std::sin(a), y, r * std::cos(a)}; }

void MeshBuilder::cylinder(float r, float y0, float y1, int seg, bool cap0, bool cap1) {
    cone(r, r, y0, y1, seg, cap0, cap1);
}

void MeshBuilder::cone(float r0, float r1, float y0, float y1, int seg, bool cap0, bool cap1) {
    std::vector<vec2> prof;
    if (cap0) prof.push_back({0, y0});
    prof.push_back({r0, y0});
    prof.push_back({r1, y1});
    if (cap1) prof.push_back({0, y1});
    lathe(prof, seg, 0, TAU, 30.f);
}

void MeshBuilder::tube(float ro, float ri, float y0, float y1, int seg, float a0, float a1) {
    std::vector<vec2> prof = {{ri, y0}, {ro, y0}, {ro, y1}, {ri, y1}, {ri, y0}};
    lathe(prof, seg, a0, a1, 30.f);
}

void MeshBuilder::lathe(const std::vector<vec2>& prof, int seg, float a0, float a1, float creaseDeg) {
    if (prof.size() < 2) return;
    bool full = std::fabs((a1 - a0) - TAU) < 1e-4f;
    int ns = (int)prof.size() - 1;
    std::vector<vec2> n2(ns);
    std::vector<bool> valid(ns);
    for (int j = 0; j < ns; ++j) {
        vec2 d = prof[j + 1] - prof[j];
        float l = length(d);
        valid[j] = l > 1e-7f;
        n2[j] = valid[j] ? vec2(d.y / l, -d.x / l) : vec2(0, 0);
    }
    float cosCrease = std::cos(creaseDeg * DEG);
    auto smoothN = [&](int j, int k) -> vec2 {
        if (k < 0 || k >= ns || !valid[k]) return n2[j];
        if (dot(n2[j], n2[k]) >= cosCrease) {
            vec2 s = n2[j] + n2[k];
            float l = length(s);
            return l > 1e-6f ? s * (1.f / l) : n2[j];
        }
        return n2[j];
    };
    int cols = seg + 1;
    for (int j = 0; j < ns; ++j) {
        if (!valid[j]) continue;
        int jp = j - 1, jn = j + 1;
        // closed profile: first/last segment neighbors
        bool closed = length(prof.front() - prof.back()) < 1e-7f;
        if (closed) { if (jp < 0) jp = ns - 1; if (jn >= ns) jn = 0; }
        vec2 nS = smoothN(j, jp), nE = smoothN(j, jn);
        uint32_t base = (uint32_t)md.v.size();
        for (int i = 0; i < cols; ++i) {
            float a = a0 + (a1 - a0) * i / seg;
            float sa = std::sin(a), ca = std::cos(a);
            vec3 p0 = ringP(prof[j].x, a, prof[j].y), p1 = ringP(prof[j + 1].x, a, prof[j + 1].y);
            vert(p0, {nS.x * sa, nS.y, nS.x * ca});
            vert(p1, {nE.x * sa, nE.y, nE.x * ca});
        }
        for (int i = 0; i < seg; ++i) {
            uint32_t a = base + i * 2, b = base + (i + 1) * 2, c = b + 1, d = a + 1;
            quad(a, b, c, d);
        }
    }
    if (!full) {
        // end caps (fan around profile centroid)
        vec2 cen(0, 0);
        int cnt = 0;
        for (const vec2& p : prof) { cen = cen + p; ++cnt; }
        cen = cen * (1.f / cnt);
        for (int e = 0; e < 2; ++e) {
            float a = e == 0 ? a0 : a1;
            vec3 t(std::cos(a), 0, -std::sin(a));
            vec3 n = e == 0 ? -t : t;
            uint32_t c = vert(ringP(cen.x, a, cen.y), n);
            for (int j = 0; j < ns; ++j) {
                if (!valid[j]) continue;
                uint32_t p0 = vert(ringP(prof[j].x, a, prof[j].y), n);
                uint32_t p1 = vert(ringP(prof[j + 1].x, a, prof[j + 1].y), n);
                tri(c, p0, p1);
            }
        }
    }
}

void MeshBuilder::sphere(float r, int seg, int rings) {
    std::vector<vec2> prof;
    for (int i = 0; i <= rings; ++i) {
        float t = -PI * 0.5f + PI * i / rings;
        prof.push_back({r * std::cos(t), r * std::sin(t)});
    }
    lathe(prof, seg, 0, TAU, 89.f);
}

void MeshBuilder::hexPrism(float af, float y0, float y1, float chamfer) {
    float R = af / std::sqrt(3.f);
    vec3 pts[6], ptsT[6];
    float Rt = R - chamfer * 1.2f;
    float yc = y1 - chamfer;
    for (int k = 0; k < 6; ++k) {
        float a = PI / 6.f + k * PI / 3.f;
        pts[k] = ringP(R, a, 0);
        ptsT[k] = ringP(Rt, a, 0);
    }
    for (int k = 0; k < 6; ++k) {
        vec3 a = pts[k], b = pts[(k + 1) % 6];
        vec3 n = normalize(vec3((a.x + b.x) * 0.5f, 0, (a.z + b.z) * 0.5f));
        flatQuad(*this, a + vec3(0, y0, 0), b + vec3(0, y0, 0), b + vec3(0, yc, 0), a + vec3(0, yc, 0), n);
        if (chamfer > 0) {
            vec3 at = ptsT[k], bt = ptsT[(k + 1) % 6];
            vec3 nc = normalize(n + vec3(0, 1.0f, 0));
            flatQuad(*this, a + vec3(0, yc, 0), b + vec3(0, yc, 0), bt + vec3(0, y1, 0), at + vec3(0, y1, 0), nc);
        }
    }
    // caps
    for (int e = 0; e < 2; ++e) {
        vec3 n(0, e ? 1.f : -1.f, 0);
        float y = e ? y1 : y0;
        uint32_t c = vert({0, y, 0}, n);
        for (int k = 0; k < 6; ++k) {
            vec3 a = (e && chamfer > 0) ? ptsT[k] : pts[k], b = (e && chamfer > 0) ? ptsT[(k + 1) % 6] : pts[(k + 1) % 6];
            uint32_t ia = vert(a + vec3(0, y, 0), n), ib = vert(b + vec3(0, y, 0), n);
            tri(c, ia, ib);
        }
    }
}

void MeshBuilder::threaded(float r, float depth, float pitch, float y0, float y1, int seg) {
    int rows = std::max(2, (int)std::ceil((y1 - y0) / pitch * 3.f));
    int cols = seg + 1;
    auto P = [&](float y, float a) {
        float ph = (y - y0) / pitch - a / TAU;
        ph -= std::floor(ph);
        float tri = 1.f - std::fabs(2.f * ph - 1.f);
        float rr = r - depth * tri;
        return ringP(rr, a, y);
    };
    uint32_t base = (uint32_t)md.v.size();
    for (int j = 0; j <= rows; ++j) {
        float y = y0 + (y1 - y0) * j / rows;
        for (int i = 0; i < cols; ++i) {
            float a = TAU * i / seg;
            vec3 p = P(y, a);
            vec3 da = P(y, a + 0.01f) - P(y, a - 0.01f);
            vec3 dy = P(y + 0.0005f, a) - P(y - 0.0005f, a);
            vec3 n = normalize(cross(da, dy));
            vert(p, n);
        }
    }
    for (int j = 0; j < rows; ++j)
        for (int i = 0; i < seg; ++i) {
            uint32_t a = base + j * cols + i, b = a + 1, c = a + cols + 1, d = a + cols;
            quad(a, b, c, d);
        }
    // tip cap
    uint32_t c = vert({0, y0, 0}, {0, -1, 0});
    for (int i = 0; i < seg; ++i) {
        uint32_t a = vert(ringP(r - depth * 0.5f, TAU * i / seg, y0), {0, -1, 0});
        uint32_t b = vert(ringP(r - depth * 0.5f, TAU * (i + 1) / seg, y0), {0, -1, 0});
        tri(c, a, b);
    }
}

void MeshBuilder::gear(float rRoot, float rTip, int teeth, float y0, float y1, float hubR) {
    std::vector<vec3> out;
    float ph = TAU / teeth;
    for (int k = 0; k < teeth; ++k) {
        float a = k * ph;
        out.push_back(ringP(rRoot, a, 0));
        out.push_back(ringP(rTip, a + ph * 0.22f, 0));
        out.push_back(ringP(rTip, a + ph * 0.48f, 0));
        out.push_back(ringP(rRoot, a + ph * 0.70f, 0));
    }
    int n = (int)out.size();
    vec3 up(0, 1, 0);
    for (int i = 0; i < n; ++i) {
        vec3 a = out[i], b = out[(i + 1) % n];
        vec3 nn = normalize(cross(b - a, up) * -1.f);
        vec3 mid = (a + b) * 0.5f;
        if (dot(nn, mid) < 0) nn = -nn;
        flatQuad(*this, a + vec3(0, y0, 0), b + vec3(0, y0, 0), b + vec3(0, y1, 0), a + vec3(0, y1, 0), nn);
    }
    for (int e = 0; e < 2; ++e) {
        vec3 nn(0, e ? 1.f : -1.f, 0);
        float y = e ? y1 : y0;
        if (hubR <= 0) {
            uint32_t c = vert({0, y, 0}, nn);
            for (int i = 0; i < n; ++i) {
                uint32_t a = vert(out[i] + vec3(0, y, 0), nn), b = vert(out[(i + 1) % n] + vec3(0, y, 0), nn);
                tri(c, a, b);
            }
        } else {
            for (int i = 0; i < n; ++i) {
                vec3 o0 = out[i], o1 = out[(i + 1) % n];
                float a0 = std::atan2(o0.x, o0.z), a1 = std::atan2(o1.x, o1.z);
                uint32_t i0 = vert(ringP(hubR, a0, y), nn), i1 = vert(o0 + vec3(0, y, 0), nn),
                         i2 = vert(o1 + vec3(0, y, 0), nn), i3 = vert(ringP(hubR, a1, y), nn);
                quad(i0, i1, i2, i3);
            }
        }
    }
    if (hubR > 0) {
        std::vector<vec2> prof = {{hubR, y1}, {hubR, y0}};
        lathe(prof, 24);
    }
}

void MeshBuilder::plateWithHole(float x0, float x1, float z0, float z1, float cx, float cz, float R,
                                float a0, float a1, float y0, float y1, int seg, int wallMask) {
    bool full = std::fabs((a1 - a0) - TAU) < 1e-4f;
    std::vector<float> angs;
    for (int k = 0; k <= seg; ++k) angs.push_back(a0 + (a1 - a0) * k / seg);
    float cxs[4] = {x0, x1, x1, x0}, czs[4] = {z0, z0, z1, z1};
    for (int k = 0; k < 4; ++k) {
        float a = std::atan2(czs[k] - cz, cxs[k] - cx);
        while (a < a0) a += TAU;
        while (a >= a0 + TAU) a -= TAU;
        if (a > a0 + 1e-4f && a < a1 - 1e-4f) angs.push_back(a);
    }
    std::sort(angs.begin(), angs.end());
    std::vector<float> ua;
    for (float a : angs)
        if (ua.empty() || a - ua.back() > 1e-5f) ua.push_back(a);
    int n = (int)ua.size();
    std::vector<vec3> C(n), P(n);
    for (int k = 0; k < n; ++k) {
        float dx = std::cos(ua[k]), dz = std::sin(ua[k]);
        C[k] = {cx + R * dx, 0, cz + R * dz};
        float tx = 1e9f, tz = 1e9f;
        if (dx > 1e-7f) tx = (x1 - cx) / dx; else if (dx < -1e-7f) tx = (x0 - cx) / dx;
        if (dz > 1e-7f) tz = (z1 - cz) / dz; else if (dz < -1e-7f) tz = (z0 - cz) / dz;
        float t = std::min(tx, tz);
        P[k] = {cx + dx * t, 0, cz + dz * t};
    }
    vec3 Y0(0, y0, 0), Y1(0, y1, 0), up(0, 1, 0);
    auto onEdge = [&](const vec3& a, const vec3& b) -> int {
        const float e = 1e-5f;
        if (std::fabs(a.x - x0) < e && std::fabs(b.x - x0) < e) return 1;
        if (std::fabs(a.x - x1) < e && std::fabs(b.x - x1) < e) return 2;
        if (std::fabs(a.z - z0) < e && std::fabs(b.z - z0) < e) return 4;
        if (std::fabs(a.z - z1) < e && std::fabs(b.z - z1) < e) return 8;
        return 0;
    };
    for (int k = 0; k + 1 < n; ++k) {
        // top / bottom
        flatQuad(*this, C[k] + Y1, C[k + 1] + Y1, P[k + 1] + Y1, P[k] + Y1, up);
        flatQuad(*this, C[k] + Y0, C[k + 1] + Y0, P[k + 1] + Y0, P[k] + Y0, -up);
        // hole wall (smooth)
        vec3 n0 = normalize(vec3(cx, 0, cz) - C[k]), n1 = normalize(vec3(cx, 0, cz) - C[k + 1]);
        uint32_t i0 = vert(C[k] + Y0, n0), i1 = vert(C[k + 1] + Y0, n1), i2 = vert(C[k + 1] + Y1, n1), i3 = vert(C[k] + Y1, n0);
        quad(i0, i1, i2, i3);
        // outer wall
        int ed = onEdge(P[k], P[k + 1]);
        if (ed && (wallMask & ed) && length(P[k + 1] - P[k]) > 1e-7f) {
            vec3 nn = normalize(cross(up, P[k + 1] - P[k]));
            vec3 mid = (P[k] + P[k + 1]) * 0.5f;
            if (dot(nn, mid - vec3((x0 + x1) * 0.5f, 0, (z0 + z1) * 0.5f)) < 0) nn = -nn;
            flatQuad(*this, P[k] + Y0, P[k + 1] + Y0, P[k + 1] + Y1, P[k] + Y1, nn);
        }
    }
    if (!full) {
        for (int e = 0; e < 2; ++e) {
            int k = e == 0 ? 0 : n - 1;
            int ed = onEdge(C[k], P[k]);
            if (ed && !(wallMask & ed)) continue;
            float a = ua[k];
            vec3 nn = e == 0 ? vec3(std::sin(a), 0, -std::cos(a)) : vec3(-std::sin(a), 0, std::cos(a));
            if (length(P[k] - C[k]) > 1e-7f) flatQuad(*this, C[k] + Y0, P[k] + Y0, P[k] + Y1, C[k] + Y1, nn);
        }
    }
}

void MeshBuilder::rectFrame(float ox0, float ox1, float oz0, float oz1, float ix0, float ix1, float iz0, float iz1,
                            float y0, float y1) {
    vec3 o[4] = {{ox0, 0, oz0}, {ox1, 0, oz0}, {ox1, 0, oz1}, {ox0, 0, oz1}};
    vec3 in[4] = {{ix0, 0, iz0}, {ix1, 0, iz0}, {ix1, 0, iz1}, {ix0, 0, iz1}};
    vec3 Y0(0, y0, 0), Y1(0, y1, 0), up(0, 1, 0);
    vec3 cen((ox0 + ox1) * 0.5f, 0, (oz0 + oz1) * 0.5f);
    for (int k = 0; k < 4; ++k) {
        int k1 = (k + 1) % 4;
        flatQuad(*this, in[k] + Y1, in[k1] + Y1, o[k1] + Y1, o[k] + Y1, up);
        flatQuad(*this, in[k] + Y0, in[k1] + Y0, o[k1] + Y0, o[k] + Y0, -up);
        vec3 mo = (o[k] + o[k1]) * 0.5f;
        vec3 no = normalize(mo - cen);
        no = std::fabs(no.x) > std::fabs(no.z) ? vec3(no.x > 0 ? 1.f : -1.f, 0, 0) : vec3(0, 0, no.z > 0 ? 1.f : -1.f);
        flatQuad(*this, o[k] + Y0, o[k1] + Y0, o[k1] + Y1, o[k] + Y1, no);
        flatQuad(*this, in[k] + Y0, in[k1] + Y0, in[k1] + Y1, in[k] + Y1, -no);
    }
}

void MeshBuilder::sweepTube(const std::vector<vec3>& path, float r, int seg, bool caps) {
    int n = (int)path.size();
    if (n < 2) return;
    std::vector<vec3> T(n), Nn(n), Bn(n);
    for (int i = 0; i < n; ++i) {
        vec3 a = path[std::max(0, i - 1)], b = path[std::min(n - 1, i + 1)];
        T[i] = normalize(b - a);
    }
    vec3 ref = std::fabs(T[0].y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0);
    Nn[0] = normalize(cross(cross(T[0], ref), T[0]));
    for (int i = 1; i < n; ++i) {
        vec3 v = Nn[i - 1] - T[i] * dot(Nn[i - 1], T[i]);
        Nn[i] = length(v) > 1e-6f ? normalize(v) : Nn[i - 1];
    }
    for (int i = 0; i < n; ++i) Bn[i] = cross(T[i], Nn[i]);
    int cols = seg + 1;
    uint32_t base = (uint32_t)md.v.size();
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < cols; ++k) {
            float a = TAU * k / seg;
            vec3 nn = Nn[i] * std::cos(a) + Bn[i] * std::sin(a);
            vert(path[i] + nn * r, nn);
        }
    for (int i = 0; i + 1 < n; ++i)
        for (int k = 0; k < seg; ++k) {
            uint32_t a = base + i * cols + k, b = a + 1, c = a + cols + 1, d = a + cols;
            quad(a, b, c, d);
        }
    if (caps) {
        for (int e = 0; e < 2; ++e) {
            int i = e ? n - 1 : 0;
            vec3 nn = e ? T[i] : -T[i];
            uint32_t c = vert(path[i], nn);
            for (int k = 0; k < seg; ++k) {
                float a0 = TAU * k / seg, a1 = TAU * (k + 1) / seg;
                uint32_t p0 = vert(path[i] + (Nn[i] * std::cos(a0) + Bn[i] * std::sin(a0)) * r, nn);
                uint32_t p1 = vert(path[i] + (Nn[i] * std::cos(a1) + Bn[i] * std::sin(a1)) * r, nn);
                tri(c, p0, p1);
            }
        }
    }
}

void MeshBuilder::helixSpring(float R, float wire, float y0, float y1, float turns, int segPerTurn, int tubeSeg) {
    std::vector<vec3> path;
    int total = std::max(8, (int)(turns * segPerTurn));
    float closed = 0.8f;  // closed end coils (turns)
    float active = std::max(0.1f, turns - 2 * closed);
    float h = y1 - y0 - wire;
    for (int i = 0; i <= total; ++i) {
        float s = turns * i / total;
        float y;
        if (s < closed) y = s * wire;
        else if (s > turns - closed) y = (closed * wire) + (h - 2 * closed * wire) + (s - (turns - closed)) * wire;
        else y = closed * wire + (s - closed) / active * (h - 2 * closed * wire);
        float a = TAU * s;
        path.push_back({R * std::sin(a), y0 + wire * 0.5f + y, R * std::cos(a)});
    }
    sweepTube(path, wire * 0.5f, tubeSeg, true);
}

void MeshBuilder::extrudeConvex(const std::vector<vec2>& poly, float y0, float y1) {
    int n = (int)poly.size();
    if (n < 3) return;
    vec3 cen(0, 0, 0);
    for (const vec2& p : poly) cen = cen + vec3(p.x, 0, p.y);
    cen = cen / (float)n;
    vec3 up(0, 1, 0);
    for (int e = 0; e < 2; ++e) {
        vec3 nn = e ? up : -up;
        float y = e ? y1 : y0;
        uint32_t c = vert(cen + vec3(0, y, 0), nn);
        for (int i = 0; i < n; ++i) {
            vec2 a = poly[i], b = poly[(i + 1) % n];
            uint32_t ia = vert({a.x, y, a.y}, nn), ib = vert({b.x, y, b.y}, nn);
            tri(c, ia, ib);
        }
    }
    for (int i = 0; i < n; ++i) {
        vec3 a(poly[i].x, 0, poly[i].y), b(poly[(i + 1) % n].x, 0, poly[(i + 1) % n].y);
        if (length(b - a) < 1e-7f) continue;
        vec3 nn = normalize(cross(up, b - a));
        if (dot(nn, (a + b) * 0.5f - cen) < 0) nn = -nn;
        flatQuad(*this, a + vec3(0, y0, 0), b + vec3(0, y0, 0), b + vec3(0, y1, 0), a + vec3(0, y1, 0), nn);
    }
}

void MeshBuilder::band(const std::vector<vec2>& loop, float z0, float z1, float thickness) {
    int n = (int)loop.size();
    if (n < 3) return;
    vec2 cen(0, 0);
    for (const vec2& p : loop) cen = cen + p;
    cen = cen * (1.f / n);
    std::vector<vec3> in(n), out(n), nor(n);
    for (int i = 0; i < n; ++i) {
        vec2 a = loop[(i + n - 1) % n], b = loop[(i + 1) % n];
        vec2 t = b - a;
        float l = length(t);
        vec2 nn = l > 1e-9f ? vec2(t.y / l, -t.x / l) : vec2(1, 0);
        if (dot(nn, loop[i] - cen) < 0) nn = nn * -1.f;
        nor[i] = {nn.x, nn.y, 0};
        in[i] = {loop[i].x, loop[i].y, 0};
        out[i] = in[i] + nor[i] * thickness;
    }
    vec3 Z0(0, 0, z0), Z1(0, 0, z1);
    for (int i = 0; i < n; ++i) {
        int j = (i + 1) % n;
        uint32_t a = vert(out[i] + Z0, nor[i]), b = vert(out[j] + Z0, nor[j]), c = vert(out[j] + Z1, nor[j]), d = vert(out[i] + Z1, nor[i]);
        quad(a, b, c, d);
        a = vert(in[i] + Z0, -nor[i]); b = vert(in[j] + Z0, -nor[j]); c = vert(in[j] + Z1, -nor[j]); d = vert(in[i] + Z1, -nor[i]);
        quad(a, b, c, d);
        flatQuad(*this, in[i] + Z1, in[j] + Z1, out[j] + Z1, out[i] + Z1, {0, 0, 1});
        flatQuad(*this, in[i] + Z0, in[j] + Z0, out[j] + Z0, out[i] + Z0, {0, 0, -1});
    }
}

std::vector<vec2> convexHull2D(std::vector<vec2> p) {
    std::sort(p.begin(), p.end(), [](const vec2& a, const vec2& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    int n = (int)p.size(), k = 0;
    if (n < 3) return p;
    std::vector<vec2> h(2 * n);
    auto cr = [](const vec2& o, const vec2& a, const vec2& b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
    for (int i = 0; i < n; ++i) {
        while (k >= 2 && cr(h[k - 2], h[k - 1], p[i]) <= 0) k--;
        h[k++] = p[i];
    }
    for (int i = n - 2, t = k + 1; i >= 0; --i) {
        while (k >= t && cr(h[k - 2], h[k - 1], p[i]) <= 0) k--;
        h[k++] = p[i];
    }
    h.resize(k - 1);
    return h;
}

std::vector<vec2> circlesHull(const std::vector<vec3>& circles, int samples) {
    std::vector<vec2> pts;
    for (const vec3& c : circles)
        for (int i = 0; i < samples; ++i) {
            float a = TAU * i / samples;
            pts.push_back({c.x + c.z * std::cos(a), c.y + c.z * std::sin(a)});
        }
    return convexHull2D(pts);
}

}  // namespace ew
