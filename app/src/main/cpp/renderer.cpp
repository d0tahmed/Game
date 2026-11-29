#include "renderer.h"
#include <algorithm>
#include <cstring>
#include <cstdio>
#include "platform.h"

namespace ew {

static const char* VS_LIT = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNrm;
layout(location=2) in vec4 iM0;
layout(location=3) in vec4 iM1;
layout(location=4) in vec4 iM2;
layout(location=5) in vec4 iM3;
layout(location=6) in vec4 iParam;
uniform mat4 uViewProj;
uniform mat4 uLightVP;
out vec3 vPos;
out vec3 vNrm;
out vec3 vObj;
out vec4 vShadow;
out vec4 vParam;
void main() {
    mat4 M = mat4(iM0, iM1, iM2, iM3);
    vec4 wp = M * vec4(aPos, 1.0);
    vPos = wp.xyz;
    vNrm = mat3(M) * aNrm;
    vObj = aPos;
    vShadow = uLightVP * wp;
    vParam = iParam;
    gl_Position = uViewProj * wp;
}
)";

static const char* FS_LIT = R"(#version 300 es
precision highp float;
precision highp sampler2DShadow;
in vec3 vPos;
in vec3 vNrm;
in vec3 vObj;
in vec4 vShadow;
in vec4 vParam;
uniform vec3 uCam;
uniform vec3 uLightDir;
uniform vec3 uAlbedo;
uniform float uMetal;
uniform float uRough;
uniform int uSurf;
uniform vec3 uEmis;
uniform vec4 uMode;      // x pass, y time, z floorY, w fog radius
uniform vec4 uGhost;
uniform vec4 uClipA;
uniform vec4 uClipB;
uniform vec3 uFog;
uniform vec3 uFogTop;
uniform vec2 uRes;
uniform sampler2DShadow uShadow;
uniform vec2 uTexel;
out vec4 frag;

float hash(vec3 p) {
    p = fract(p * 0.3183099 + vec3(0.71, 0.113, 0.419));
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}
float vnoise(vec3 x) {
    vec3 i = floor(x);
    vec3 f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i), hash(i + vec3(1, 0, 0)), f.x), mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x), mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
vec3 envMap(vec3 r, float rough) {
    float y = r.y;
    vec3 c = mix(vec3(0.025, 0.027, 0.03), vec3(0.17, 0.18, 0.2), smoothstep(-0.35, 0.9, y));
    float w = mix(0.03, 0.45, rough);
    float box = smoothstep(0.78 - w, 0.92, y) * (1.0 - 0.55 * rough);
    c += vec3(1.9, 1.82, 1.7) * box;
    float side = smoothstep(0.93 - w * 1.6, 0.985, abs(r.x)) * smoothstep(-0.25, 0.25, y) * (1.0 - smoothstep(0.55, 0.8, y));
    c += vec3(0.95, 1.0, 1.15) * side * (1.0 - 0.5 * rough);
    float back = smoothstep(0.9 - w * 1.5, 0.99, -r.z) * smoothstep(-0.1, 0.4, y) * (1.0 - smoothstep(0.6, 0.85, y));
    c += vec3(1.1, 0.8, 0.55) * back * 0.55 * (1.0 - 0.5 * rough);
    c += vec3(0.07, 0.055, 0.04) * smoothstep(0.0, -0.8, y);
    return c;
}
float D_GGX(float NoH, float a) {
    float a2 = a * a;
    float d = NoH * NoH * (a2 - 1.0) + 1.0;
    return a2 / (3.14159 * d * d + 1e-6);
}
float V_Smith(float NoV, float NoL, float a) {
    float k = a * 0.5;
    return 0.25 / ((NoV * (1.0 - k) + k) * (NoL * (1.0 - k) + k) + 1e-5);
}
float shadowPCF(vec3 N, vec3 L) {
    vec3 p = vShadow.xyz / vShadow.w * 0.5 + 0.5;
    if (p.z >= 1.0 || p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) return 1.0;
    float bias = 0.0008 + 0.0015 * (1.0 - clamp(dot(N, L), 0.0, 1.0));
    p.z -= bias;
    vec2 t = uTexel;
    float s = texture(uShadow, vec3(p.xy + vec2(-0.6, -0.6) * t, p.z));
    s += texture(uShadow, vec3(p.xy + vec2(0.6, -0.6) * t, p.z));
    s += texture(uShadow, vec3(p.xy + vec2(-0.6, 0.6) * t, p.z));
    s += texture(uShadow, vec3(p.xy + vec2(0.6, 0.6) * t, p.z));
    return s * 0.25;
}
vec3 aces(vec3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}
vec3 blackbody(float t) {
    return vec3(1.0, 0.25, 0.04) * smoothstep(0.25, 0.6, t) * 3.0 + vec3(0.6, 0.45, 0.15) * smoothstep(0.65, 1.0, t) * 4.0;
}
void main() {
    int pass = int(uMode.x + 0.5);
    if (pass == 3) {
        // glow volume (gas, flame) clipped to a cylinder
        if (uClipA.w > 0.0) {
            vec3 d = vPos - uClipA.xyz;
            float h = dot(d, uClipB.xyz);
            vec3 radial = d - uClipB.xyz * h;
            if (h < 0.0 || h > uClipB.w || dot(radial, radial) > uClipA.w * uClipA.w) discard;
        }
        vec3 Ng = normalize(vNrm);
        vec3 Vg = normalize(uCam - vPos);
        float f = abs(dot(Ng, Vg));
        float soft = 0.35 + 0.65 * (1.0 - f);
        frag = vec4(uGhost.rgb * uGhost.a * vParam.z * soft, 1.0);
        return;
    }
    vec3 N = normalize(vNrm);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCam - vPos);
    vec3 albedo = uAlbedo;
    float rough = uRough;
    float metal = uMetal;
    float ao = 1.0;
    if (uSurf == 1) {
        float n = vnoise(vObj * 520.0) * 0.5 + vnoise(vObj * 2100.0) * 0.5;
        albedo *= 0.9 + 0.17 * n;
        rough = clamp(rough + (n - 0.5) * 0.16, 0.05, 1.0);
    } else if (uSurf == 2) {
        float n = vnoise(vec3(vObj.x * 40.0, vObj.y * 3000.0, vObj.z * 3000.0));
        rough = clamp(rough + (n - 0.5) * 0.12, 0.03, 1.0);
        albedo *= 0.94 + 0.1 * n;
    } else if (uSurf == 3) {
        float n = vnoise(vObj * 1800.0);
        albedo *= 0.88 + 0.24 * n;
        rough = clamp(rough + (n - 0.5) * 0.25, 0.05, 1.0);
    } else if (uSurf == 5) {
        vec2 q = vPos.xz;
        float n = vnoise(vec3(q * 9.0, 0.0)) * 0.5 + vnoise(vec3(q * 55.0, 3.0)) * 0.3 + vnoise(vec3(q * 240.0, 7.0)) * 0.2;
        albedo = vec3(0.26, 0.255, 0.25) * (0.75 + 0.45 * n);
        vec2 g = abs(fract(q / 1.2) - 0.5);
        float seam = smoothstep(0.497, 0.4995, max(g.x, g.y));
        albedo *= 1.0 - 0.45 * seam;
        rough = 0.62 - 0.25 * n;
        metal = 0.0;
    }
    // lubed parts are glossier, damaged parts tinted
    rough = clamp(rough - vParam.w * 0.0, 0.03, 1.0);
    vec3 L = normalize(-uLightDir);
    vec3 H = normalize(L + V);
    float NoL = clamp(dot(N, L), 0.0, 1.0);
    float NoV = clamp(dot(N, V), 0.001, 1.0);
    float NoH = clamp(dot(N, H), 0.0, 1.0);
    float VoH = clamp(dot(V, H), 0.0, 1.0);
    float a = max(rough * rough, 0.0025);
    vec3 f0 = mix(vec3(0.04), albedo, metal);
    vec3 diffC = albedo * (1.0 - metal);
    vec3 F = f0 + (1.0 - f0) * pow(1.0 - VoH, 5.0);
    float sh = shadowPCF(N, L);
    vec3 key = vec3(3.1, 2.95, 2.75);
    vec3 direct = (diffC / 3.14159 + F * D_GGX(NoH, a) * V_Smith(NoV, NoL, a)) * NoL * key * sh;
    vec3 L2 = normalize(vec3(-0.6, 0.35, -0.7));
    vec3 H2 = normalize(L2 + V);
    float NoL2 = clamp(dot(N, L2), 0.0, 1.0);
    vec3 fill = (diffC / 3.14159 + f0 * D_GGX(clamp(dot(N, H2), 0.0, 1.0), max(a, 0.05)) * 0.25) * NoL2 * vec3(0.55, 0.65, 0.85);
    float hemi = N.y * 0.5 + 0.5;
    vec3 amb = diffC * mix(vec3(0.05, 0.045, 0.04), vec3(0.2, 0.21, 0.24), hemi);
    vec3 Fr = f0 + (max(vec3(1.0 - rough), f0) - f0) * pow(1.0 - NoV, 5.0);
    vec3 R = reflect(-V, N);
    vec3 spec = Fr * envMap(R, rough) * mix(1.0, 0.55, rough);
    // ground contact darkening for floor
    if (uSurf == 5) {
        float d = length(vPos.xz);
        ao = 1.0;
        spec *= 0.4;
    }
    vec3 col = (direct + fill + amb + spec) * ao + uEmis;
    col += blackbody(vParam.y);
    if (vParam.w > 0.0) col = mix(col, col * vec3(1.6, 0.35, 0.25) + vec3(0.12, 0.0, 0.0), vParam.w);
    float rim = pow(1.0 - NoV, 2.0);
    col += uGhost.rgb * vParam.x * (0.25 + 1.4 * rim);
    float alpha = 1.0;
    if (pass == 1) {
        float pulse = 0.65 + 0.35 * sin(uMode.y * 5.0);
        col = uGhost.rgb * (0.18 + 1.1 * rim) * pulse + col * 0.08;
        alpha = (0.28 + 0.45 * rim) * pulse * uGhost.a;
    } else if (pass == 2) {
        col = col * 0.55 + vec3(0.25, 0.55, 0.85) * rim * 0.6;
        alpha = (0.1 + 0.55 * rim) * vParam.z;
    }
    if (uSurf == 5) {
        float d = length(vPos.xz - vec2(0.3, -0.2));
        float fade = smoothstep(uMode.w * 0.3, uMode.w, d);
        vec3 tm = aces(col * 0.9);
        tm = pow(tm, vec3(1.0 / 2.2));
        vec2 uv = gl_FragCoord.xy / uRes;
        vec3 bg = mix(uFog, uFogTop, smoothstep(0.0, 1.0, uv.y));
        vec2 q = uv - vec2(0.5, 0.55);
        q.x *= uRes.x / uRes.y;
        bg *= 0.55 + 0.45 * (1.0 - smoothstep(0.35, 1.25, length(q)));
        bg += vec3(1.1, 1.0, 0.85) * exp(-dot(q, q) * 4.0) * 0.06;
        frag = vec4(mix(tm, bg, fade), 1.0);
        return;
    }
    col = aces(col * 0.9);
    col = pow(col, vec3(1.0 / 2.2));
    frag = vec4(col, alpha);
}
)";

static const char* VS_SHADOW = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=2) in vec4 iM0;
layout(location=3) in vec4 iM1;
layout(location=4) in vec4 iM2;
layout(location=5) in vec4 iM3;
uniform mat4 uLightVP;
void main() {
    mat4 M = mat4(iM0, iM1, iM2, iM3);
    gl_Position = uLightVP * (M * vec4(aPos, 1.0));
}
)";
static const char* FS_SHADOW = R"(#version 300 es
precision mediump float;
out vec4 frag;
void main() { frag = vec4(1.0); }
)";

static const char* VS_BG = R"(#version 300 es
out vec2 vUv;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    vUv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.9999, 1.0);
}
)";
static const char* FS_BG = R"(#version 300 es
precision mediump float;
in vec2 vUv;
uniform vec3 uTop;
uniform vec3 uBot;
uniform vec2 uRes;
out vec4 frag;
void main() {
    vec3 c = mix(uBot, uTop, smoothstep(0.0, 1.0, vUv.y));
    vec2 q = vUv - vec2(0.5, 0.55);
    q.x *= uRes.x / uRes.y;
    float v = 1.0 - smoothstep(0.35, 1.25, length(q));
    c *= 0.55 + 0.45 * v;
    float spot = exp(-dot(q, q) * 4.0) * 0.06;
    c += vec3(spot * 1.1, spot, spot * 0.85);
    float n = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    c += (n - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";

static const char* VS_PART = R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aCol;
layout(location=2) in float aSize;
uniform mat4 uViewProj;
uniform float uScale;
out vec4 vCol;
void main() {
    vec4 cp = uViewProj * vec4(aPos, 1.0);
    gl_Position = cp;
    gl_PointSize = clamp(aSize * uScale / max(cp.w, 0.05), 1.0, 256.0);
    vCol = aCol;
}
)";
static const char* FS_PART = R"(#version 300 es
precision mediump float;
in vec4 vCol;
out vec4 frag;
void main() {
    vec2 d = gl_PointCoord * 2.0 - 1.0;
    float r = dot(d, d);
    if (r > 1.0) discard;
    float a = (1.0 - r) * (1.0 - r);
    frag = vec4(vCol.rgb * a * vCol.a, a * vCol.a);
}
)";

static GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        EW_LOGE("shader compile error: %s", log);
    }
    return s;
}

GLuint Renderer::compile(const char* vs, const char* fs) {
    GLuint p = glCreateProgram();
    GLuint a = compileShader(GL_VERTEX_SHADER, vs), b = compileShader(GL_FRAGMENT_SHADER, fs);
    glAttachShader(p, a);
    glAttachShader(p, b);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(p, sizeof log, nullptr, log);
        EW_LOGE("program link error: %s", log);
    }
    glDeleteShader(a);
    glDeleteShader(b);
    return p;
}

bool Renderer::init() {
    progLit = compile(VS_LIT, FS_LIT);
    progShadow = compile(VS_SHADOW, FS_SHADOW);
    progBg = compile(VS_BG, FS_BG);
    progPart = compile(VS_PART, FS_PART);
    uVP = glGetUniformLocation(progLit, "uViewProj");
    uLVP = glGetUniformLocation(progLit, "uLightVP");
    uCam = glGetUniformLocation(progLit, "uCam");
    uLDir = glGetUniformLocation(progLit, "uLightDir");
    uAlb = glGetUniformLocation(progLit, "uAlbedo");
    uMetal = glGetUniformLocation(progLit, "uMetal");
    uRough = glGetUniformLocation(progLit, "uRough");
    uSurf = glGetUniformLocation(progLit, "uSurf");
    uEmis = glGetUniformLocation(progLit, "uEmis");
    uMode = glGetUniformLocation(progLit, "uMode");
    uGhost = glGetUniformLocation(progLit, "uGhost");
    uShadowTex = glGetUniformLocation(progLit, "uShadow");
    uTexel = glGetUniformLocation(progLit, "uTexel");
    uClipA = glGetUniformLocation(progLit, "uClipA");
    uClipB = glGetUniformLocation(progLit, "uClipB");
    uFog = glGetUniformLocation(progLit, "uFog");
    uFogTop = glGetUniformLocation(progLit, "uFogTop");
    uRes = glGetUniformLocation(progLit, "uRes");
    uSVP = glGetUniformLocation(progShadow, "uLightVP");
    uBgTop = glGetUniformLocation(progBg, "uTop");
    uBgBot = glGetUniformLocation(progBg, "uBot");
    uBgRes = glGetUniformLocation(progBg, "uRes");
    uPVP = glGetUniformLocation(progPart, "uViewProj");
    uPScale = glGetUniformLocation(progPart, "uScale");
    glGenBuffers(1, &instVbo);
    glGenBuffers(1, &partVbo);
    glGenVertexArrays(1, &partVao);
    glBindVertexArray(partVao);
    glBindBuffer(GL_ARRAY_BUFFER, partVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 32, (void*)12);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 32, (void*)28);
    glBindVertexArray(0);
    glGenVertexArrays(1, &bgVao);
    createShadowTarget(wantShadow);
    lightD = normalize(vec3(-0.42f, -0.86f, -0.30f));
    instCap = 0;
    // re-upload meshes after a context loss
    std::vector<MeshData> copy = std::move(cpuCopy);
    cpuCopy.clear();
    meshes.clear();
    for (const MeshData& md : copy) upload(md);
    ready = true;
    return progLit != 0;
}

void Renderer::onContextLost() {
    // GL objects are gone with the context; forget handles but keep CPU copies
    for (auto& m : meshes) m = GpuMesh{};
    progLit = progShadow = progBg = progPart = 0;
    instVbo = partVbo = partVao = bgVao = shFbo = shTex = 0;
    shSize = 0;
    ready = false;
}

void Renderer::createShadowTarget(int size) {
    if (shTex) glDeleteTextures(1, &shTex);
    if (shFbo) glDeleteFramebuffers(1, &shFbo);
    shSize = size;
    glGenTextures(1, &shTex);
    glBindTexture(GL_TEXTURE_2D, shTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size, size, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &shFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, shFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shTex, 0);
    GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) EW_LOGE("shadow fbo incomplete 0x%x", st);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::resize(int w, int h) { vw = std::max(1, w); vh = std::max(1, h); }

int Renderer::upload(const MeshData& md) {
    GpuMesh g;
    cpuCopy.push_back(md);
    if (md.idx.empty()) { meshes.push_back(g); return (int)meshes.size() - 1; }
    glGenVertexArrays(1, &g.vao);
    glBindVertexArray(g.vao);
    glGenBuffers(1, &g.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, md.v.size() * sizeof(Vtx), md.v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)12);
    glGenBuffers(1, &g.ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
    if (md.v.size() < 65535) {
        std::vector<uint16_t> s(md.idx.begin(), md.idx.end());
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, s.size() * 2, s.data(), GL_STATIC_DRAW);
        g.itype = GL_UNSIGNED_SHORT;
    } else {
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, md.idx.size() * 4, md.idx.data(), GL_STATIC_DRAW);
        g.itype = GL_UNSIGNED_INT;
    }
    g.count = (GLsizei)md.idx.size();
    for (int i = 0; i < 5; ++i) {
        glEnableVertexAttribArray(2 + i);
        glVertexAttribDivisor(2 + i, 1);
    }
    glBindVertexArray(0);
    meshes.push_back(g);
    return (int)meshes.size() - 1;
}

void Renderer::releaseMeshes() {
    for (auto& g : meshes) {
        if (g.vao) glDeleteVertexArrays(1, &g.vao);
        if (g.vbo) glDeleteBuffers(1, &g.vbo);
        if (g.ibo) glDeleteBuffers(1, &g.ibo);
    }
    meshes.clear();
    cpuCopy.clear();
}

void Renderer::setMaterial(int id, const MaterialDef& m) {
    if (id >= 0 && id < 64) mats[id] = m;
}

void Renderer::begin(const CameraState& c, float t) {
    cam = c;
    time = t;
    cmds.clear();
}

void Renderer::setParticles(const std::vector<Particle>& ps) { parts = ps; }

void Renderer::bindInstanceAttribs(int first) {
    glBindBuffer(GL_ARRAY_BUFFER, instVbo);
    size_t base = (size_t)first * sizeof(InstanceData);
    for (int i = 0; i < 4; ++i) glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)(base + i * 16));
    glVertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)(base + 64));
}

void Renderer::setMatUniforms(int mat, uint8_t pass, const Batch& b) {
    const MaterialDef& m = mats[std::max(0, std::min(63, mat))];
    glUniform3f(uAlb, m.albedo.x, m.albedo.y, m.albedo.z);
    glUniform1f(uMetal, m.metal);
    glUniform1f(uRough, m.rough);
    glUniform1i(uSurf, m.surf);
    glUniform3f(uEmis, m.emissive.x, m.emissive.y, m.emissive.z);
    glUniform4f(uGhost, b.color.x, b.color.y, b.color.z, b.color.w);
    glUniform4f(uClipA, b.clipA.x, b.clipA.y, b.clipA.z, b.clipA.w);
    glUniform4f(uClipB, b.clipB.x, b.clipB.y, b.clipB.z, b.clipB.w);
    (void)pass;
}

void Renderer::drawBatches(const std::vector<Batch>& batches, bool shadowPass, GLuint prog) {
    int curMat = -1;
    uint8_t curPass = 255;
    for (const Batch& b : batches) {
        if (b.mesh < 0 || b.mesh >= (int)meshes.size()) continue;
        const GpuMesh& g = meshes[b.mesh];
        if (!g.vao || !g.count) continue;
        if (!shadowPass) {
            if (b.pass != curPass) {
                curPass = b.pass;
                float floorY = -0.86f;
                glUniform4f(uMode, (float)b.pass, time, floorY, 3.2f);
                curMat = -1;
            }
            if (b.mat != curMat || b.pass == PASS_GHOST || b.pass == PASS_GLOW) {
                setMatUniforms(b.mat, b.pass, b);
                curMat = b.mat;
            }
        }
        glBindVertexArray(g.vao);
        bindInstanceAttribs(b.first);
        glDrawElementsInstanced(GL_TRIANGLES, g.count, g.itype, nullptr, b.count);
        lastCalls++;
        lastTris += g.count / 3 * b.count;
    }
    glBindVertexArray(0);
    (void)prog;
}

void Renderer::render() {
    if (!ready) return;
    lastCalls = 0;
    lastTris = 0;
    if (shSize != wantShadow) createShadowTarget(wantShadow);

    // ---- sort & batch
    std::vector<int> order(cmds.size());
    for (size_t i = 0; i < cmds.size(); ++i) order[i] = (int)i;
    vec3 cp = cam.pos;
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        const DrawCmd& A = cmds[a];
        const DrawCmd& Bc = cmds[b];
        if (A.pass != Bc.pass) return A.pass < Bc.pass;
        if (A.pass == PASS_XRAY || A.pass == PASS_GLOW) {
            float da = length(A.model.translation() - cp), db = length(Bc.model.translation() - cp);
            return da > db;
        }
        if (A.mat != Bc.mat) return A.mat < Bc.mat;
        return A.mesh < Bc.mesh;
    });
    inst.clear();
    std::vector<Batch> batches, shadowBatches;
    auto pushInst = [&](const DrawCmd& c) {
        InstanceData d;
        std::memcpy(d.m, c.model.m, sizeof d.m);
        d.p[0] = c.params.x; d.p[1] = c.params.y; d.p[2] = c.params.z; d.p[3] = c.params.w;
        inst.push_back(d);
    };
    for (int i : order) {
        const DrawCmd& c = cmds[i];
        bool canMerge = !batches.empty() && batches.back().mesh == c.mesh && batches.back().mat == c.mat && batches.back().pass == c.pass &&
                        c.pass == PASS_OPAQUE;
        if (canMerge) batches.back().count++;
        else batches.push_back({c.mesh, c.mat, c.pass, (int)inst.size(), 1, c.color, c.clipA, c.clipB});
        pushInst(c);
    }
    // shadow casters (opaque only), sorted by mesh
    std::vector<int> sh;
    for (size_t i = 0; i < cmds.size(); ++i)
        if (cmds[i].pass == PASS_OPAQUE && cmds[i].shadow) sh.push_back((int)i);
    std::sort(sh.begin(), sh.end(), [&](int a, int b) { return cmds[a].mesh < cmds[b].mesh; });
    for (int i : sh) {
        const DrawCmd& c = cmds[i];
        if (!shadowBatches.empty() && shadowBatches.back().mesh == c.mesh) shadowBatches.back().count++;
        else shadowBatches.push_back({c.mesh, 0, PASS_OPAQUE, (int)inst.size(), 1, {}, {}, {}});
        pushInst(c);
    }
    glBindBuffer(GL_ARRAY_BUFFER, instVbo);
    size_t bytes = inst.size() * sizeof(InstanceData);
    if (bytes > instCap) {
        instCap = bytes * 2 + 4096;
        glBufferData(GL_ARRAY_BUFFER, instCap, nullptr, GL_DYNAMIC_DRAW);
    } else {
        glBufferData(GL_ARRAY_BUFFER, instCap, nullptr, GL_DYNAMIC_DRAW);  // orphan
    }
    if (bytes) glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, inst.data());

    // ---- shadow pass
    vec3 ld = lightD;
    vec3 eye = shCenter - ld * (shRadius * 2.f);
    mat4 lv = lookAt(eye, shCenter, std::fabs(ld.y) > 0.95f ? vec3(1, 0, 0) : vec3(0, 1, 0));
    mat4 lp = ortho(-shRadius, shRadius, -shRadius, shRadius, 0.05f, shRadius * 4.f);
    lightVP = lp * lv;
    glBindFramebuffer(GL_FRAMEBUFFER, shFbo);
    glViewport(0, 0, shSize, shSize);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.6f, 3.0f);
    glUseProgram(progShadow);
    glUniformMatrix4fv(uSVP, 1, GL_FALSE, lightVP.m);
    drawBatches(shadowBatches, true, progShadow);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // ---- main pass
    glViewport(0, 0, vw, vh);
    glClearColor(clearBottom.x, clearBottom.y, clearBottom.z, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // background
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glUseProgram(progBg);
    glUniform3f(uBgTop, clearTop.x, clearTop.y, clearTop.z);
    glUniform3f(uBgBot, clearBottom.x, clearBottom.y, clearBottom.z);
    glUniform2f(uBgRes, (float)vw, (float)vh);
    glBindVertexArray(bgVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glUseProgram(progLit);
    mat4 vp = cam.proj * cam.view;
    glUniformMatrix4fv(uVP, 1, GL_FALSE, vp.m);
    glUniformMatrix4fv(uLVP, 1, GL_FALSE, lightVP.m);
    glUniform3f(uCam, cam.pos.x, cam.pos.y, cam.pos.z);
    glUniform3f(uLDir, ld.x, ld.y, ld.z);
    glUniform2f(uTexel, 1.f / shSize, 1.f / shSize);
    glUniform3f(uFog, clearBottom.x, clearBottom.y, clearBottom.z);
    glUniform3f(uFogTop, clearTop.x, clearTop.y, clearTop.z);
    glUniform2f(uRes, (float)vw, (float)vh);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, shTex);
    glUniform1i(uShadowTex, 0);

    std::vector<Batch> opq, ghost, xray, glow;
    for (const Batch& b : batches) {
        if (b.pass == PASS_OPAQUE) opq.push_back(b);
        else if (b.pass == PASS_GHOST) ghost.push_back(b);
        else if (b.pass == PASS_XRAY) xray.push_back(b);
        else glow.push_back(b);
    }
    glDisable(GL_BLEND);
    drawBatches(opq, false, progLit);
    // translucent passes
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_CULL_FACE);
    drawBatches(xray, false, progLit);
    drawBatches(ghost, false, progLit);
    glBlendFunc(GL_ONE, GL_ONE);
    drawBatches(glow, false, progLit);
    // particles
    if (!parts.empty()) {
        std::vector<float> buf;
        buf.reserve(parts.size() * 8);
        for (int pass = 0; pass < 2; ++pass) {
            buf.clear();
            for (const Particle& p : parts) {
                if ((p.additive != 0) != (pass == 1)) continue;
                float t = p.life / std::max(0.001f, p.maxLife);
                float fade = std::min(1.f, (1.f - t) * 3.f) * std::min(1.f, t * 8.f + 0.2f);
                buf.insert(buf.end(), {p.p.x, p.p.y, p.p.z, p.c.x, p.c.y, p.c.z, p.c.w * fade, p.size * (1.f + p.grow * t)});
            }
            if (buf.empty()) continue;
            glUseProgram(progPart);
            glUniformMatrix4fv(uPVP, 1, GL_FALSE, vp.m);
            glUniform1f(uPScale, cam.proj.m[5] * vh * 0.5f);
            glBindVertexArray(partVao);
            glBindBuffer(GL_ARRAY_BUFFER, partVbo);
            glBufferData(GL_ARRAY_BUFFER, buf.size() * 4, buf.data(), GL_STREAM_DRAW);
            if (pass == 0) glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            else glBlendFunc(GL_ONE, GL_ONE);
            glDrawArrays(GL_POINTS, 0, (GLsizei)(buf.size() / 8));
            glBindVertexArray(0);
            lastCalls++;
        }
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
}

}  // namespace ew
