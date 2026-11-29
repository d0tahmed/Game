#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include "../../app/src/main/cpp/game.h"
using namespace ew;
int main(){ EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d,0,0); EGLint a[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_DEPTH_SIZE,24,EGL_NONE}; EGLConfig c; EGLint n; eglChooseConfig(d,a,&c,1,&n); EGLint pa[]={EGL_WIDTH,320,EGL_HEIGHT,180,EGL_NONE}; EGLSurface s=eglCreatePbufferSurface(d,c,pa); eglBindAPI(EGL_OPENGL_ES_API); EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE}; EGLContext x=eglCreateContext(d,c,0,ca); eglMakeCurrent(d,s,s,x);
 Game g; g.onSurfaceCreated(); g.onSurfaceChanged(1280,720); double t=1; g.command("load","build|thumper450",0); for(int i=0;i<5;i++){t+=1/30.;g.frame(t);} g.command("safe","0.03,0.16,0.03,0.3",0); for(int i=0;i<60;i++){t+=1/30.;g.frame(t); g.drainEvents();}
 float tl[64]; g.telemetry(tl,64); printf("roll %.2f\n", tl[T_ROLL]); }
