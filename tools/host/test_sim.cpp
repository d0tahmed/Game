#include "../../app/src/main/cpp/sim.h"
#include <cstdio>
using namespace ew;
int main(){
  for (auto& s : engineCatalog()) {
    EngineLayout L = computeLayout(s); EngineSim sim; sim.setup(s, L);
    float pk,pkr,pn,pnr; sim.theoretical(pk,pkr,pn,pnr);
    SimInputs in; in.ignition=true; in.starter=true; float t=0; float dt=1.f/240;
    float rpmCrank=0; int cn=0;
    while(t<3 && !sim.running){ sim.step(dt,in); t+=dt; if(t>0.3){rpmCrank+=sim.rpm;cn++;} }
    float tstart=t; in.starter=false;
    for(int i=0;i<240*4;i++) sim.step(dt,in);
    float idle=sim.rpm, idleT=sim.torque;
    sim.startDyno(); in.throttle=1; int k=0; while(!sim.dynoDone && k<240*60){ sim.step(dt,in); k++; }
    printf("end rpm %.0f ", sim.rpm); printf("%-11s theo %5.0fkW(%4.0fhp)@%5.0f %4.0fNm@%5.0f | start %.2fs crank %.0frpm idle %.0f | dyno %5.1fkW@%5.0f %4.0fNm@%5.0f pts=%d t=%.1fs boost=%.2f\n",
      s.id.c_str(), pk, pk*1.341, pkr, pn, pnr, tstart, cn?rpmCrank/cn:0, idle, sim.peakKw, sim.peakKwRpm, sim.peakNm, sim.peakNmRpm, sim.curveN, k*dt, sim.boost);
  }
}
