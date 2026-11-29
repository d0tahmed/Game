// Robot player: drives full build & repair sessions through the public Game API.
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include <cstdlib>
#include <regex>
#include <string>
#include <vector>
#include <map>
#include "../../app/src/main/cpp/game.h"
using namespace ew;
static Game* g; static double T = 1;
static std::vector<std::string> evs;
static std::string lastTray, lastReport;
static int frames(int k) { for (int i=0;i<k;i++){ T+=1.0/30; g->frame(T); for (auto& e: g->drainEvents()) { evs.push_back(e); if (e.find("\"t\":\"tray\"")!=std::string::npos) lastTray=e; if (e.find("\"t\":\"report\"")!=std::string::npos) lastReport=e; if (getenv("EV")) fprintf(stderr,"EV %s\n",e.c_str()); } } return 0; }
static float tel(int i){ float t[64]; g->telemetry(t,64); return t[i]; }
static std::vector<std::pair<int,int>> trayItems(){ std::vector<std::pair<int,int>> o; std::regex re("\\{\"k\":(\\d+),\"name\":\"[^\"]*\",\"cat\":\"[^\"]*\",\"n\":(\\d+)"); for (auto it=std::sregex_iterator(lastTray.begin(),lastTray.end(),re); it!=std::sregex_iterator(); ++it) o.push_back({std::stoi((*it)[1]), std::stoi((*it)[2])}); return o; }
static void handleFastening(int& torqueOps, int& aligns) {
    for (int guard=0; guard<4000; ++guard) {
        frames(1);
        if (tel(T_TQ_ACTIVE) > 0.5f) {
            float tg = tel(T_TQ_TARGET);
            g->setTorqueHold(true);
            int k=0; while (tel(T_TQ_NOW) < tg*0.985f && k++<400) frames(1);
            g->setTorqueHold(false); frames(2); torqueOps++;
            continue;
        }
        if (tel(T_ALIGN) > 0.5f && tel(T_ALIGN) < 1.5f) { g->command("ringAngle","",tel(T_ALIGN_TGT)); g->command("ringSet","",0); aligns++; continue; }
        if (tel(T_ALIGN) > 1.5f) { float t=tel(T_ALIGN_VAL); int s=0; while (std::fabs(t)>0.5f && s++<10){ g->command("timingShift","", t>0?-1.f:1.f); frames(1); t=tel(T_ALIGN_VAL);} g->command("timingSet","",0); aligns++; continue; }
        break;
    }
}
static bool assembleAll(int maxSteps) {
    int torqueOps=0, aligns=0, steps=0;
    while (steps++ < maxSteps) {
        frames(2);
        handleFastening(torqueOps, aligns);
        if (tel(T_COMPLETE) > 0.5f) { fprintf(stderr,"  complete after %d steps, %d torque pulls, %d aligns\n", steps, torqueOps, aligns); return true; }
        auto items = trayItems();
        int pick=-1; for (auto& it: items) if (it.second>0) { pick=it.first; break; }
        if (pick<0) { frames(20); continue; }
        g->command("installAll","",(float)pick);
        frames(45);
    }
    fprintf(stderr,"  NOT complete: installed %.0f/%.0f\n", tel(T_INSTALLED), tel(T_TOTAL));
    for (auto& it: trayItems()) fprintf(stderr,"   tray k=%d n=%d\n", it.first, it.second);
    return false;
}
static void runAndDyno() {
    g->command("run","",0); frames(5);
    g->command("starter","",1); frames(60); g->command("starter","",0); frames(60);
    fprintf(stderr,"  running=%.0f rpm=%.0f oil=%.0f\n", tel(T_RUNNING), tel(T_RPM), tel(T_OIL));
    g->command("dyno","",0); int k=0; while (k++<1200 && (tel(T_DYNO)>0.5f || k<5)) frames(1);
    frames(10);
    g->command("xray","",1); frames(30);
    g->command("finish","",0); frames(3);
    fprintf(stderr,"  report: %s\n", lastReport.c_str());
}
int main(int argc, char** argv) {
    setenv("EGL_PLATFORM","surfaceless",1);
    EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d,nullptr,nullptr);
    EGLint a[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_RED_SIZE,8,EGL_DEPTH_SIZE,24,EGL_NONE}; EGLConfig c; EGLint n;
    eglChooseConfig(d,a,&c,1,&n); EGLint pa[]={EGL_WIDTH,320,EGL_HEIGHT,180,EGL_NONE}; EGLSurface s=eglCreatePbufferSurface(d,c,pa); eglBindAPI(EGL_OPENGL_ES_API);
    EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE}; EGLContext x=eglCreateContext(d,c,EGL_NO_CONTEXT,ca); eglMakeCurrent(d,s,s,x);
    g = new Game(); g->onSurfaceCreated(); g->onSurfaceChanged(320,180);
    std::vector<std::string> ids; for (int i=1;i<argc;i++) ids.push_back(argv[i]); if (ids.empty()) ids={"thumper450","street16","v8_62"};
    for (auto& id : ids) {
        fprintf(stderr,"BUILD %s\n", id.c_str());
        g->command("tools","",32); g->command("lube","",1);
        g->command("load","build|"+id,0); frames(3);
        if (assembleAll(1500)) runAndDyno();
    }
    // repair flow
    fprintf(stderr,"REPAIR street16 rodbearing:2\n");
    g->command("load","repair|street16|rodbearing:2",0); frames(3);
    g->command("diag","oil",0); frames(2);
    // tear down everything removable until damaged parts are out (simple: remove all removable repeatedly)
    g->command("removeMode","",1); frames(2);
    for (int pass=0; pass<400; ++pass) {
        auto items = trayItems(); int pick=-1;
        for (auto& it: items) if (it.second>0 && it.first!=PK_BLOCK) { pick=it.first; break; }
        if (pick<0) break;
        g->command("installAll","",(float)pick); frames(30);
        if (tel(T_INSTALLED) <= 1) break;
    }
    fprintf(stderr,"  after teardown installed=%.0f cost=%.0f\n", tel(T_INSTALLED), tel(T_COST));
    g->command("removeMode","",0); frames(2);
    g->command("newParts","",1);
    if (assembleAll(1500)) runAndDyno();
    // resume/serialize test
    g->command("load","build|street16",0); frames(3); g->command("installAll","",PK_MAIN_SHELL_UP); frames(40);
    g->command("save","",0); frames(2);
    std::string saved; for (auto& e: evs) if (e.find("\"t\":\"save\"")!=std::string::npos) saved=e;
    fprintf(stderr,"SAVE len=%zu\n", saved.size());
    return 0;
}
