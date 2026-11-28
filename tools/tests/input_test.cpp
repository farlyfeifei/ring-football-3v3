#include <stdio.h>
#include "input.h"
void px_fill(int,int,int,int,uint16_t){}
// script: list of (down?, duration ms)
int run(Game&g, BtnFSM&b, uint32_t&t, bool down, int ms, int*evs){
  int n=0; for(int k=0;k<ms;k++){ int e=b.feed(down,t++,g); if(e) evs[n++]=e; } return n;
}
int main(){
  int fails=0;
  auto mk=[&](Game&g,BtnFSM&b,uint32_t&t){ g.init(5); g.phase=2; g.restart(); g.goalTimer=0; t=1000; int e[8]; run(g,b,t,false,100,e); };
  struct Case{const char*name; int seq[12]; int expect[4]; int ne; bool attack;};
  Case cs[]={
    {"single click attack",{1,80,0,400,-1},{1},1,true},
    {"double click attack",{1,80,0,120,1,80,0,400,-1},{3},1,true},
    {"slow 2 clicks attack",{1,80,0,350,1,80,0,400,-1},{1,1},2,true},
    {"hold attack",{1,600,0,400,-1},{2},1,true},
    {"click then hold attack",{1,80,0,100,1,600,0,400,-1},{2},1,true},
    {"defense click immediate",{1,80,0,50,-1},{1},1,false},
    {"defense double = 2 switches",{1,80,0,120,1,80,0,50,-1},{1,1},2,false},
  };
  for(auto&c:cs){
    Game g; BtnFSM b; uint32_t t; mk(g,b,t);
    if(!c.attack){ g.holdT=1; g.holdI=1; }
    int evs[16], n=0;
    for(int k=0;k<12 && c.seq[k]>=0;k+=2){ int tmp[16]; int m=run(g,b,t,c.seq[k]==1,c.seq[k+1],tmp); for(int j=0;j<m;j++) evs[n++]=tmp[j]; }
    bool ok=n==c.ne; for(int j=0;ok&&j<n;j++) ok=evs[j]==c.expect[j];
    printf("%-30s events:", c.name); for(int j=0;j<n;j++) printf(" %d",evs[j]); printf("  %s\n", ok?"OK":"FAIL"); if(!ok) fails++;
  }
  // back pass reaches our GK and GK then distributes
  int okBP=0, gkPass=0, N=100;
  for(int s=0;s<N;s++){
    Game g; g.init(300+s); g.phase=2; g.restart(); g.goalTimer=0;
    for(int f=0;f<20;f++) g.update();
    if(g.holdT!=0){ g.holdT=0; g.holdI=1; g.syncBall(); }
    g.tackleGrace=30;
    g.userClick(3);
    int got=0;
    for(int f=0;f<90;f++){ g.update(); if(g.holdT==0&&g.holdI==0){got=1;break;} if(g.holdT>=0 && !(g.holdT==0&&g.holdI==0)) break; }
    okBP+=got;
    if(got){ for(int f=0;f<60;f++){ g.update(); if(g.holdT!=0||g.holdI!=0){ if(g.holdT<0||g.holdT==0) gkPass++; break; } } }
  }
  printf("back-pass reached own GK: %d/%d ; GK then distributed within 2s: %d/%d\n", okBP,N,gkPass,okBP);
  return fails;
}
