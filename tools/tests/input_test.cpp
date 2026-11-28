#include <stdio.h>
#include "input.h"
void px_fill(int,int,int,int,uint16_t){}
int run(Game&g, BtnFSM&b, uint32_t&t, bool down, int ms, int*evs){
  int n=0; for(int k=0;k<ms;k++){ int e=b.feed(down,t++,g); if(e) evs[n++]=e; } return n;
}
int main(){
  int fails=0;
  auto mk=[&](Game&g,BtnFSM&b,uint32_t&t){ g.init(5); g.phase=2; g.restart(); g.goalTimer=0; t=1000; int e[8]; run(g,b,t,false,100,e); };
  struct Case{const char*name; int seq[16]; int expect[6]; int ne; int mode;}; // mode 0 attack, 1 defense, 2 goal pause, 3 menu
  Case cs[]={
    {"single click attack",{1,80,0,400,-1},{1},1,0},
    {"double click attack",{1,80,0,120,1,80,0,400,-1},{3},1,0},
    {"triple click attack",{1,80,0,120,1,80,0,120,1,80,0,400,-1},{4},1,0},
    {"slow 2 clicks attack",{1,80,0,350,1,80,0,400,-1},{1,1},2,0},
    {"double then late 3rd",{1,80,0,120,1,80,0,350,1,80,0,400,-1},{3,1},2,0},
    {"hold attack",{1,600,0,400,-1},{2},1,0},
    {"click then hold attack",{1,80,0,100,1,600,0,400,-1},{2},1,0},
    {"defense click immediate",{1,80,0,50,-1},{1},1,1},
    {"defense double = 2 switches",{1,80,0,120,1,80,0,50,-1},{1,1},2,1},
    {"defense triple = 2 sw + exit",{1,80,0,120,1,80,0,120,1,80,0,50,-1},{1,1,4},3,1},
    {"defense slow 3 = 3 switches",{1,80,0,350,1,80,0,350,1,80,0,50,-1},{1,1,1},3,1},
    {"goal-pause triple exits",{1,80,0,120,1,80,0,120,1,80,0,50,-1},{1,1,4},3,2},
    {"menu triple = 3 clicks",{1,80,0,120,1,80,0,120,1,80,0,50,-1},{1,1,1},3,3},
    {"menu hold confirm",{1,600,0,50,-1},{2},1,3},
  };
  for(auto&c:cs){
    Game g; BtnFSM b; uint32_t t; mk(g,b,t);
    if(c.mode==1){ g.holdT=1; g.holdI=1; }
    if(c.mode==2){ g.goalTimer=60; g.goalTeam=0; }
    if(c.mode==3){ g.phase=0; g.menuSel=0; }
    int evs[16], n=0;
    for(int k=0;k<16 && c.seq[k]>=0;k+=2){ int tmp[16]; int m=run(g,b,t,c.seq[k]==1,c.seq[k+1],tmp); for(int j=0;j<m;j++) evs[n++]=tmp[j]; }
    bool ok=n==c.ne; for(int j=0;ok&&j<n;j++) ok=evs[j]==c.expect[j];
    printf("%-32s events:", c.name); for(int j=0;j<n;j++) printf(" %d",evs[j]); printf("  %s\n", ok?"OK":"FAIL"); if(!ok) fails++;
  }
  // back pass still works; triple exit shows EXIT then returns to the level menu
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

  int exitOK=0;
  for(int mode=0;mode<3;mode++){ // attack, defense, goal pause
    Game g; BtnFSM b; uint32_t t; mk(g,b,t);
    if(mode==1){ g.holdT=1; g.holdI=1; }
    if(mode==2){ g.goalTimer=80; }
    int evs[16], n=0; int seq[]={1,80,0,120,1,80,0,120,1,80,0,50,-1};
    for(int k=0;seq[k]>=0;k+=2){ int tmp[16]; int m=run(g,b,t,seq[k]==1,seq[k+1],tmp); for(int j=0;j<m;j++) evs[n++]=tmp[j]; }
    bool got4=false; for(int j=0;j<n;j++) if(evs[j]==4) got4=true;
    if(!got4){ printf("exit event missing mode %d\n",mode); fails++; continue; }
    g.userClick(4);
    if(g.exitFlash<=0){ printf("no EXIT banner mode %d\n",mode); fails++; continue; }
    int guard=0; while(g.exitFlash>0 && guard++<40) g.update();
    if(g.phase==0 && g.exitFlash==0 && !g.over) exitOK++; else { printf("did not reach menu mode %d phase=%d flash=%d\n",mode,g.phase,g.exitFlash); fails++; }
  }
  printf("triple-click EXIT then menu: %d/3 modes (attack, defense, goal pause)\n", exitOK);

  // hold during a pending first-click must still shoot, not exit or pass
  {
    Game g; BtnFSM b; uint32_t t; mk(g,b,t);
    int evs[8],n=0; int seq[]={1,80,0,80,1,600,0,50,-1};
    for(int k=0;seq[k]>=0;k+=2){ int tmp[8]; int m=run(g,b,t,seq[k]==1,seq[k+1],tmp); for(int j=0;j<m;j++) evs[n++]=tmp[j]; }
    bool ok=n==1&&evs[0]==2; printf("pending click then hold = shoot only: %s\n", ok?"OK":"FAIL"); if(!ok) fails++;
  }
  return fails;
}
