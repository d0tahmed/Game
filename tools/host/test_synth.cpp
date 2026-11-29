#include "../../app/src/main/cpp/synth.h"
#include "../../app/src/main/cpp/engine_spec.h"
#include <cstdio>
#include <vector>
#include <cmath>
using namespace ew;
static void wav(const char* fn, const std::vector<float>& st, int sr){
  FILE* f=fopen(fn,"wb"); int n=st.size()/2; int bytes=n*4;
  auto w32=[&](int v){fwrite(&v,4,1,f);}; auto w16=[&](short v){fwrite(&v,2,1,f);};
  fwrite("RIFF",1,4,f); w32(36+bytes); fwrite("WAVEfmt ",1,8,f); w32(16); w16(1); w16(2); w32(sr); w32(sr*4); w16(4); w16(16); fwrite("data",1,4,f); w32(bytes);
  for(float x: st){ int v=(int)(x*32767); if(v>32767)v=32767; if(v<-32768)v=-32768; w16((short)v);} fclose(f);
}
int main(int argc,char**argv){
  int sr=48000;
  for (const char* id : {"street16","v8_62","boxer20","diesel25","thumper450","v12_60"}) {
    const EngineSpec* s = findEngine(id); EngineLayout L = computeLayout(*s);
    Synth* sy = new Synth(); sy->init(sr);
    EngineAudioConfig c; c.cyl=s->cylinders; c.banks=L.banks.size(); c.diesel=s->fuel==Fuel::Diesel; c.ohv=s->vt==Valvetrain::OHV; c.boostMax=s->boostBar; c.exhaustLen=s->exhaustLen; c.muffler=s->mufflerCut; c.bark=s->bark; c.redline=s->redline; c.rumble = s->cylinders==8?1.f:(s->layout==Layout::Boxer?0.9f:0.25f);
    for(int i=0;i<c.cyl;i++){c.fireDeg[i]=L.cyl[i].fireDeg; c.bank[i]=L.cyl[i].bank; c.runnerDelay[i]=0.0006f + (s->unequalHeaders>0.5f ? (i%2)*0.0012f:0) + L.cyl[i].pos*0.0002f;}
    sy->configure(c);
    std::vector<float> out; std::vector<float> buf(512);
    auto run=[&](float secs, float rpm0, float rpm1, float thr, float load, bool runn, bool crank){
      int blocks = secs*sr/256; double rms=0; float pk=0;
      for(int b=0;b<blocks;b++){ float t=(float)b/blocks; float rpm=rpm0+(rpm1-rpm0)*t; sy->setEngine(rpm,thr,load,runn,crank, s->boostBar*thr*std::min(1.f,rpm/3000.f)); sy->render(buf.data(),256); for(int i=0;i<512;i++){out.push_back(buf[i]); rms+=buf[i]*buf[i]; pk=std::max(pk,std::fabs(buf[i]));} }
      printf("   seg rpm %5.0f-%5.0f thr %.2f rms %.3f peak %.3f\n", rpm0,rpm1,thr, std::sqrt(rms/(blocks*512)), pk);
    };
    printf("%s\n", id);
    sy->trigger(SFX_TORQUE_CLICK);
    run(0.6,0,0,0,0,false,false);
    run(1.0,180,220,0,0,false,true);
    run(2.0,s->idle,s->idle,0.02,0.05,true,false);
    run(3.0,s->idle,s->redline,1.0,1.0,true,false);
    run(1.5,s->redline,s->idle*1.5,0.0,0.0,true,false);
    char fn[128]; snprintf(fn,sizeof fn,"/tmp/claude-0/-home-user-Game/b1586ac7-a7f8-56a5-a4c4-9f699798e6c4/scratchpad/%s.wav",id); wav(fn,out,sr);
    delete sy;
  }
  // sfx
  Synth* sy = new Synth(); sy->init(sr); std::vector<float> out, buf(512);
  for(int k=0;k<SFX_COUNT;k++){ sy->trigger((Sfx)k); double rms=0; float pk=0; for(int b=0;b<sr*0.9/256;b++){ sy->render(buf.data(),256); for(float x:buf){out.push_back(x); rms+=x*x; pk=std::max(pk,std::fabs(x));}} printf("sfx %2d peak %.3f rms %.4f\n",k,pk,std::sqrt(rms/(sr*0.9*2))); }
  wav("/tmp/claude-0/-home-user-Game/b1586ac7-a7f8-56a5-a4c4-9f699798e6c4/scratchpad/sfx.wav",out,sr);
  { Synth* m = new Synth(); m->init(sr); m->setMusic(1.f); std::vector<float> o2, b2(512); double rms=0; float pk=0;
    for (int b=0;b<sr*20/256;b++){ m->render(b2.data(),256); for(float x:b2){o2.push_back(x); rms+=x*x; pk=std::max(pk,std::fabs(x));} }
    printf("music rms %.4f peak %.3f\n", std::sqrt(rms/o2.size()), pk);
    wav("/tmp/claude-0/-home-user-Game/b1586ac7-a7f8-56a5-a4c4-9f699798e6c4/scratchpad/music.wav",o2,sr); }
}
