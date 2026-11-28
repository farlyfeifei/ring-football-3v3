#include <stdio.h>
#include "game.h"
void px_fill(int,int,int,int,uint16_t){}
int main(int argc,char**argv){
  int matches=argc>1?atoi(argv[1]):40;
  printf("| diff | score R:B /90s | red win/draw/loss | shots R / B | on-target R / B | goals per shot R / B | xG per match R / B | GK saves R / B | pass compl. R / B | back-passes /90s | red poss |\n|---|---|---|---|---|---|---|---|---|---|---|\n");
  for(int d=0; d<3; d++){
    long gR=0,gB=0,sh[2]={0,0},on[2]={0,0},sv[2]={0,0},pa[2]={0,0},po[2]={0,0},bp=0,redF=0,F=0; double xg[2]={0,0}; int W=0,D=0,L=0;
    for(int m=0;m<matches;m++){
      Game s; s.init(5000+m*17+d*7); s.setDiff(d); s.phase=2; s.restart();
      int redStart=0, prev=s.holdT, guard=0, lastAct=0;
      while(!s.over && guard++<30*200){
        if(s.goalTimer==0){
          if(s.holdT!=0){
            float tx=s.holdT==1?s.p[1][s.holdI].x:s.bx, ty=s.holdT==1?s.p[1][s.holdI].y:s.by;
            s.ctrl=s.dist(s.p[0][1].x,s.p[0][1].y,tx,ty)<=s.dist(s.p[0][2].x,s.p[0][2].y,tx,ty)?1:2; s.userHold=true;
          } else {
            s.userHold=false;
            int held=s.frame-redStart;
            if(s.holdI!=0 && held>10 && (int)s.frame-lastAct>9){   // human-ish reaction ~0.3s
              float sx=s.p[0][s.holdI].x, sy=s.p[0][s.holdI].y;
              float dline=PX1-sx;                                   // model-independent shooting rule: shoot once in range
              float pv; int mt=s.bestPass(0,s.holdI,false,pv);
              float nd=s.markedBy(0,sx,sy);
              if(dline<=34.f && sy>PY0+8 && sy<PY1-8) { s.userClick(2); lastAct=s.frame; }
              else if(nd<7 && sx<50 && (s.frame%7)==0) { s.userClick(3); lastAct=s.frame; }
              else if(mt>=0 && pv>0.10f && (nd<9 || held>50)) { s.userClick(1); lastAct=s.frame; }
            }
          }
        }
        s.update();
        if(prev!=0 && s.holdT==0) redStart=s.frame;
        if(s.holdT==0) redF++;
        F++; prev=s.holdT;
      }
      gR+=s.score[0]; gB+=s.score[1];
      if(s.score[0]>s.score[1])W++; else if(s.score[0]==s.score[1])D++; else L++;
      for(int t=0;t<2;t++){ sh[t]+=s.stShots[t]; on[t]+=s.stOn[t]; sv[t]+=s.stSaves[t]; pa[t]+=s.stPassAtt[t]; po[t]+=s.stPassOK[t]; xg[t]+=s.stXG[t]; }
      bp+=s.stBack;
    }
    float n=matches;
    printf("| %s x%.2f | %.2f : %.2f | %d/%d/%d | %.1f / %.1f | %.0f%% / %.0f%% | %.0f%% / %.0f%% | %.2f / %.2f | %.1f / %.1f | %.0f%% / %.0f%% | %.1f | %.0f%% |\n",
      Game::diffName(d), Game().M*0+0.8*(d==0?1.5:(d==1?1.8:2.16)), gR/n, gB/n, W,D,L, sh[0]/n, sh[1]/n,
      sh[0]?100.*on[0]/sh[0]:0, sh[1]?100.*on[1]/sh[1]:0, sh[0]?100.*gR/sh[0]:0, sh[1]?100.*gB/sh[1]:0,
      xg[0]/n, xg[1]/n, sv[0]/n, sv[1]/n, pa[0]?100.*po[0]/pa[0]:0, pa[1]?100.*po[1]/pa[1]:0, bp/n, 100.*redF/F);
  }
}
