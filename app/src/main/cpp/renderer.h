// Enginewright - OpenGL ES 3.0 renderer (instanced PBR, shadow map, x-ray, glow, particles)
#pragma once
#include <GLES3/gl3.h>
#include <vector>
#include "ew_math.h"
#include "mesh.h"

namespace ew {

struct MaterialDef {
    vec3 albedo{0.5f, 0.5f, 0.5f};
    float metal = 0, rough = 0.5f;
    int surf = 0;
    vec3 emissive{0, 0, 0};
};

enum DrawPass : uint8_t { PASS_OPAQUE = 0, PASS_GHOST = 1, PASS_XRAY = 2, PASS_GLOW = 3 };

struct DrawCmd {
    int mesh = -1;
    int mat = 0;
    uint8_t pass = PASS_OPAQUE;
    bool shadow = true;
    mat4 model;
    vec4 params{0, 0, 1, 0};  // x highlight, y heat(0..1), z alpha, w damage tint
    vec4 color{1, 1, 1, 1};   // ghost/glow color
    vec4 clipA{0, 0, 0, 0};   // glow clip: cylinder base point.xyz, radius
    vec4 clipB{0, 0, 0, 0};   // glow clip: axis.xyz, length
};

struct Particle {
    vec3 p, v;
    vec4 c;
    float size, life, maxLife, grow;
    uint8_t additive;
};

struct CameraState {
    mat4 view, proj;
    vec3 pos;
};

class Renderer {
public:
    bool init();
    void onContextLost();
    void resize(int w, int h);
    int upload(const MeshData& md);
    void releaseMeshes();
    void setMaterial(int id, const MaterialDef& m);
    MaterialDef& material(int id) { return mats[id]; }

    void begin(const CameraState& cam, float time);
    void draw(const DrawCmd& c) { cmds.push_back(c); }
    void setParticles(const std::vector<Particle>& ps);
    void setShadowBounds(const vec3& center, float radius) { shCenter = center; shRadius = radius; }
    void setShadowSize(int s) { wantShadow = s; }
    void render();

    int width() const { return vw; }
    int height() const { return vh; }
    int drawCalls() const { return lastCalls; }
    int triangles() const { return lastTris; }
    vec3 lightDir() const { return lightD; }
    vec3 clearTop{0.2f, 0.21f, 0.235f}, clearBottom{0.06f, 0.062f, 0.07f};

private:
    struct GpuMesh { GLuint vao = 0, vbo = 0, ibo = 0; GLsizei count = 0; GLenum itype = GL_UNSIGNED_SHORT; };
    struct Batch { int mesh, mat; uint8_t pass; int first, count; vec4 color, clipA, clipB; };
    struct InstanceData { float m[16]; float p[4]; };

    GLuint compile(const char* vs, const char* fs);
    void createShadowTarget(int size);
    void bindInstanceAttribs(int firstInstance);
    void drawBatches(const std::vector<Batch>& batches, bool shadowPass, GLuint prog);
    void setMatUniforms(int mat, uint8_t pass, const Batch& b);

    std::vector<GpuMesh> meshes;
    std::vector<MeshData> cpuCopy;
    MaterialDef mats[64];
    std::vector<DrawCmd> cmds;
    std::vector<Particle> parts;
    CameraState cam;
    float time = 0;
    int vw = 1, vh = 1;
    GLuint progLit = 0, progShadow = 0, progBg = 0, progPart = 0;
    GLuint instVbo = 0, partVbo = 0, partVao = 0, bgVao = 0;
    GLuint shFbo = 0, shTex = 0;
    int shSize = 0, wantShadow = 2048;
    vec3 shCenter{0, 0, 0};
    float shRadius = 1.5f;
    vec3 lightD;
    mat4 lightVP;
    int lastCalls = 0, lastTris = 0;
    std::vector<InstanceData> inst;
    size_t instCap = 0;
    // uniform locations (lit)
    GLint uVP = -1, uLVP = -1, uCam = -1, uLDir = -1, uAlb = -1, uMetal = -1, uRough = -1, uSurf = -1, uEmis = -1, uMode = -1,
          uGhost = -1, uShadowTex = -1, uTexel = -1, uClipA = -1, uClipB = -1, uFog = -1, uFogTop = -1, uRes = -1;
    GLint uSVP = -1;
    GLint uBgTop = -1, uBgBot = -1, uBgRes = -1;
    GLint uPVP = -1, uPScale = -1;
    bool ready = false;
};

}  // namespace ew
