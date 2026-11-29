// Enginewright - procedural mesh construction
#pragma once
#include <vector>
#include <cstdint>
#include "ew_math.h"

namespace ew {

struct Vtx {
    float px, py, pz;
    float nx, ny, nz;
};

struct MeshData {
    std::vector<Vtx> v;
    std::vector<uint32_t> idx;
    vec3 bmin{0, 0, 0}, bmax{0, 0, 0};
    void computeBounds();
    void append(const MeshData& o);
    bool empty() const { return idx.empty(); }
};

// Builder applying a current transform to all emitted primitives.
// Convention: rotational primitives revolve around local +Y.
// Plates/extrusions are defined in the local XZ plane and extruded along Y.
class MeshBuilder {
public:
    explicit MeshBuilder(MeshData& out) : md(out) {}
    void setXf(const mat4& m);
    void resetXf() { setXf(mat4::identity()); }
    const mat4& xf() const { return M; }

    uint32_t vert(const vec3& p, const vec3& n);
    void tri(uint32_t a, uint32_t b, uint32_t c);
    void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d);  // CCW

    void box(const vec3& c, const vec3& h);
    void roundedBox(const vec3& c, const vec3& h, float r, int seg = 3);
    void cylinder(float r, float y0, float y1, int seg, bool cap0 = true, bool cap1 = true);
    void cone(float r0, float r1, float y0, float y1, int seg, bool cap0 = true, bool cap1 = true);
    void tube(float ro, float ri, float y0, float y1, int seg, float a0 = 0.f, float a1 = TAU);
    // profile: (radius, y) points; consecutive points form surface segments
    void lathe(const std::vector<vec2>& prof, int seg, float a0 = 0.f, float a1 = TAU, float creaseDeg = 40.f);
    void sphere(float r, int seg, int rings);
    void hexPrism(float acrossFlats, float y0, float y1, float chamfer = 0.f);
    void threaded(float r, float depth, float pitch, float y0, float y1, int seg = 12);
    void gear(float rRoot, float rTip, int teeth, float y0, float y1, float hubR = 0.f);
    // rect [x0,x1]x[z0,z1] with circular cut centered (cx,cz) radius R over angle range, extruded y0..y1
    // wallMask bits: 1=x0 edge,2=x1 edge,4=z0 edge,8=z1 edge
    void plateWithHole(float x0, float x1, float z0, float z1, float cx, float cz, float R,
                       float a0, float a1, float y0, float y1, int seg = 32, int wallMask = 15);
    void rectFrame(float ox0, float ox1, float oz0, float oz1, float ix0, float ix1, float iz0, float iz1,
                   float y0, float y1);
    void sweepTube(const std::vector<vec3>& path, float r, int seg, bool caps = true);
    void helixSpring(float R, float wire, float y0, float y1, float turns, int segPerTurn = 16, int tubeSeg = 6);
    void extrudeConvex(const std::vector<vec2>& polyXZ, float y0, float y1);
    // closed loop in local XY plane, band extruded along Z, thickness outward (convex loop, CCW)
    void band(const std::vector<vec2>& loopXY, float z0, float z1, float thickness);

private:
    MeshData& md;
    mat4 M;
    mat4 N;  // normal matrix
};

// Helpers
std::vector<vec2> convexHull2D(std::vector<vec2> pts);
std::vector<vec2> circlesHull(const std::vector<vec3>& circles /* x,y,r */, int samplesPerCircle = 48);

}  // namespace ew
