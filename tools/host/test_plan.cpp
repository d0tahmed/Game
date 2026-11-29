#include "../../app/src/main/cpp/assembly.h"
#include <cstdio>
using namespace ew;
int main(){
  for (auto& s : engineCatalog()) {
    Plan p = buildPlan(s);
    size_t verts=0, tris=0; for (auto& m: p.meshes){verts+=m.v.size(); tris+=m.idx.size()/3;}
    // solvability
    std::vector<bool> ins(p.parts.size(),false); ins[p.block]=true; int count=1; bool prog=true;
    while(prog){prog=false; for(size_t i=0;i<p.parts.size();++i){ if(ins[i]) continue; bool ok=true; for(int r:p.parts[i].req) if(!ins[r]) {ok=false;break;} if(ok){ins[i]=true;count++;prog=true;} }}
    printf("%-12s parts=%4zu meshes=%3zu verts=%7zu tris=%7zu solvable=%d/%zu  pins:", s.id.c_str(), p.parts.size(), p.meshes.size(), verts, tris, count, p.parts.size());
    for (auto& c : p.L.cyl) printf(" %d:%.0f", c.number, c.alphaDeg);
    printf("  banks:"); for (auto& b : p.L.banks) printf(" %.0f", b.betaDeg);
    printf("\n");
    for(size_t i=0;i<p.parts.size();++i) if(!ins[i]) printf("   unsolved: %s\n", p.parts[i].label.c_str());
  }
}
