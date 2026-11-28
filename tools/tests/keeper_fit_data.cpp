#include <stdio.h>
#include "game.h"
void px_fill(int,int,int,int,uint16_t){}
int main(){
  FILE*f=fopen("/tmp/gkfit.csv","w"); fprintf(f,"d,team,margin,dx,goal\n");
  for(int d=0;d<3;d++) for(int m=0;m<120;m++){
    Game s; s.init(9000+m*13+d*5); s.setDiff(d); s.phase=2; s.restart(); int guard=0,lastAct=0,redStart=0,prev=s.holdT;
    while(!s.over&&guard++<6000){
      float mg[2],dd[2]; for(int T=0;T<2;T++){ mg[T]=dd[T]=0; if(s.holdT==T&&s.holdI>0){ float sx=s.p[T][s.holdI].x,sy=s.p[T][s.holdI].y; s.pBeatKeeper(T,sx,sy,s.aimY(T)); mg[T]=s.lastMargin; dd[T]=s.lastDx; } }
      int on0=s.stOn[0],on1=s.stOn[1];
      if(s.goalTimer==0){ if(s.holdT!=0){ float tx=s.holdT==1?s.p[1][s.holdI].x:s.bx, ty=s.holdT==1?s.p[1][s.holdI].y:s.by;
        s.ctrl=s.dist(s.p[0][1].x,s.p[0][1].y,tx,ty)<=s.dist(s.p[0][2].x,s.p[0][2].y,tx,ty)?1:2; s.userHold=true;}
        else { s.userHold=false; int held=s.frame-redStart; if(s.holdI!=0&&held>12&&(int)s.frame-lastAct>9){ float sx=s.p[0][s.holdI].x,sy=s.p[0][s.holdI].y; float x=s.xG(0,sx,sy); float pv; int mt=s.bestPass(0,s.holdI,false,pv); float nd=s.markedBy(0,sx,sy);
          if(x>=0.22f||(x>=0.12f&&nd<7)){s.userClick(2);lastAct=s.frame;} else if(mt>=0&&pv>0.10f&&(nd<9||held>50)){s.userClick(1);lastAct=s.frame;} } } }
      if(s.stOn[0]==on0) s.update();
      int T=-1; if(s.stOn[0]>on0)T=0; else if(s.stOn[1]>on1)T=1;
      if(prev!=0&&s.holdT==0) redStart=s.frame; prev=s.holdT;
      if(T>=0){ int sc=s.score[T]; int k=0; while(s.holdT<0&&s.score[T]==sc&&k++<200) s.update();
        bool blocked = s.holdT==1-T && s.holdI!=0;
        if(!blocked) fprintf(f,"%d,%d,%.2f,%.2f,%d\n",d,T,mg[T],dd[T],s.score[T]>sc?1:0);
        if(s.holdT==0) redStart=s.frame; prev=s.holdT; }
    }
  }
  fclose(f);
}
