#include <stdio.h>
#include "game.h"
void px_fill(int,int,int,int,uint16_t){}
int main(){
  for(int d=0;d<3;d++) for(int T=0;T<2;T++){
  long onN=0,onG=0,onS=0,onB=0,n=0,goal=0,save=0,blk=0,own=0,wide=0,on=0; double xg=0,pon=0,pnb=0,pbk=0;
  for(int m=0;m<40;m++){
    Game s; s.init(5000+m*17+d*7); s.setDiff(d); s.phase=2; s.restart(); int guard=0,redStart=0,prev=s.holdT,lastAct=0;
    while(!s.over&&guard++<6000){
      int sh=s.stShots[T], o=s.stOn[T];
      float a=0,b=0,c=0; if(s.holdT==T&&s.holdI>0){ float sx=s.p[T][s.holdI].x,sy=s.p[T][s.holdI].y; a=s.pOnTarget(T,sx,sy); b=s.pNotBlocked(T,sx,sy,s.goalLineX(T),s.aimY(T)); c=s.pBeatKeeper(T,sx,sy,s.aimY(T)); }
      if(s.goalTimer==0){ if(s.holdT!=0){ float tx=s.holdT==1?s.p[1][s.holdI].x:s.bx, ty=s.holdT==1?s.p[1][s.holdI].y:s.by;
        s.ctrl=s.dist(s.p[0][1].x,s.p[0][1].y,tx,ty)<=s.dist(s.p[0][2].x,s.p[0][2].y,tx,ty)?1:2; s.userHold=true;}
        else { s.userHold=false; int held=s.frame-redStart; if(s.holdI!=0&&held>12&&(int)s.frame-lastAct>9){ float sx=s.p[0][s.holdI].x,sy=s.p[0][s.holdI].y; float x=s.xG(0,sx,sy); float pv; int mt=s.bestPass(0,s.holdI,false,pv); float nd=s.markedBy(0,sx,sy);
          if(x>=0.22f||(x>=0.12f&&nd<7)){s.userClick(2);lastAct=s.frame;} else if(mt>=0&&pv>0.10f&&(nd<9||held>50)){s.userClick(1);lastAct=s.frame;} } } }
      int sc=s.score[T];
      s.update();
      if(prev!=0&&s.holdT==0) redStart=s.frame; prev=s.holdT;
      if(s.stShots[T]>sh){ n++; bool isOn=s.stOn[T]>o; on+=isOn; pon+=a; pnb+=b; pbk+=c;
        int f=0; while(s.holdT<0&&s.score[T]==sc&&f++<200) s.update();
        if(isOn){onN++; if(s.score[T]>sc) onG++; else if(s.holdT==1-T&&s.holdI==0) onS++; else if(s.holdT==1-T) onB++;}
        if(s.score[T]>sc) goal++; else if(s.holdT==1-T&&s.holdI==0) save++; else if(s.holdT==1-T) blk++; else if(s.holdT==T) own++; else wide++;
        if(s.holdT==0) redStart=s.frame; prev=s.holdT; }
    }}
  printf("diff %d %s shots %ld: on %.0f%% (model %.0f%%) | goal %.0f%% save %.0f%% blocked/intercepted %.0f%% own-recover %.0f%% other %.0f%% | model notBlocked %.0f%% beatGK %.0f%%\n",
    d,T?"BLUE":"RED ",n,100.*on/n,100*pon/n,100.*goal/n,100.*save/n,100.*blk/n,100.*own/n,100.*wide/n,100*pnb/n,100*pbk/n);
  printf("     on-target only: n=%ld goal %.0f%% GK %.0f%% blocked %.0f%%\n",onN,100.*onG/onN,100.*onS/onN,100.*onB/onN);
  }
}
