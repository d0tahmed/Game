// Offscreen host harness: renders game frames to PPM for visual verification
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../../app/src/main/cpp/game.h"
using namespace ew;
int main(int argc, char** argv) {
    int W = 1280, H = 720;
    std::string engine = argc > 1 ? argv[1] : "street16";
    std::string mode = argc > 2 ? argv[2] : "showcase";
    std::string out = argc > 3 ? argv[3] : "out.ppm";
    float yaw = argc > 4 ? atof(argv[4]) : -999, pitch = argc > 5 ? atof(argv[5]) : -999, zoom = argc > 6 ? atof(argv[6]) : 1;
    EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(d, nullptr, nullptr);
    EGLint a[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_NONE};
    EGLConfig c; EGLint n;
    eglChooseConfig(d, a, &c, 1, &n);
    EGLint pa[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE};
    EGLSurface s = eglCreatePbufferSurface(d, c, pa);
    eglBindAPI(EGL_OPENGL_ES_API);
    EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext x = eglCreateContext(d, c, EGL_NO_CONTEXT, ca);
    eglMakeCurrent(d, s, s, x);
    Game* g = new Game();
    g->onSurfaceCreated();
    g->onSurfaceChanged(W, H);
    double t = 1.0;
    auto frames = [&](int k) { for (int i = 0; i < k; ++i) { t += 1.0 / 30; g->frame(t); auto ev = g->drainEvents(); if (getenv("EV")) for (auto& e : ev) fprintf(stderr, "EV %s\n", e.c_str()); } };
    if (mode == "build") g->command("load", "build|" + engine, 0);
    else if (mode == "run") { g->command("showcase", engine, 0); }
    else g->command("showcase", engine, 0);
    frames(5);
    if (getenv("SAFE")) g->command("safe", getenv("SAFE"), 0);
    if (mode == "xray") { g->command("xray", "", 1); g->command("slowmo", "", 0.05f); frames(60); }
    if (mode == "explode") { g->command("explode", "", 1); frames(60); }
    if (mode == "bench") { g->command("load", "build|" + engine, 0); frames(3); g->command("installAll", "", PK_PISTON); g->command("installAll","",PK_ROD); frames(40); g->command("camera","bench",0); frames(40); }
    if (mode == "partial") {
        g->command("load", "build|" + engine, 0); frames(3);
        g->command("tools","",1);
        for (int k : {PK_MAIN_SHELL_UP, PK_CRANK, PK_MAIN_SHELL_LO, PK_MAIN_CAP}) { g->command("installAll","",k); frames(45);}
        g->command("installAll","",PK_MAIN_BOLT); frames(60);
        g->setTorqueHold(true); frames(40); g->setTorqueHold(false); frames(5);
        g->command("select","",PK_MAIN_BOLT); frames(30);
    }
    if (mode == "ghost") { g->command("load", "build|" + engine, 0); frames(3); g->command("installAll","",PK_MAIN_SHELL_UP); frames(50); g->command("select","",PK_CRANK); frames(50); }
    if (mode == "headbolts") { g->command("showcase", engine, 0); frames(3); g->command("removeMode","",1); frames(2);
        for (int k : {PK_INTAKE_BOLT, PK_FUEL_RAIL_BOLT}) { g->command("installAll","",k); frames(30);} g->command("removeMode","",0); frames(5); }
    if (mode == "xrayclose") { g->command("xray", "", 1); g->command("slowmo", "", 0.03f); frames(20); g->touch(1, 2.2f, 0, 0, 0); frames(50); }
    if (yaw > -998) { g->touch(4, 0, 0, 0, 0); }
    frames(30);
    if (yaw > -998) { g->touch(0, yaw, pitch, 0, 0); g->touch(1, zoom, 0, 0, 0); frames(40); }
    float tel[64]; int tn = g->telemetry(tel, 64);
    fprintf(stderr, "calls=%.0f tris=%.0f installed=%.0f/%.0f rpm=%.0f\n", tel[T_CALLS], tel[T_TRIS], tel[T_INSTALLED], tel[T_TOTAL], tel[T_RPM]);
    std::vector<unsigned char> px(W * H * 4);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    FILE* f = fopen(out.c_str(), "wb");
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int y = H - 1; y >= 0; --y) for (int xx = 0; xx < W; ++xx) fwrite(&px[(y * W + xx) * 4], 1, 3, f);
    fclose(f);
    (void)tn;
    return 0;
}
