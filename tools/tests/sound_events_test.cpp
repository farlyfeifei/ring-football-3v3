#include <stdio.h>
#include "game.h"
void px_fill(int,int,int,int,uint16_t){}
int main(){
  Game g; g.init(1); g.toMenu(); printf("after toMenu mask=%d (expect 0)\n",g.sndMask);
  g.setDiff(1); g.phase=2; g.restart(); printf("match start mask=%d (expect 1 whistle)\n",g.sndMask); g.sndMask=0;
  // force a red goal
  g.p[1][0].y=30; g.p[1][0].ty=30; g.p[0][1].x=100; g.p[0][1].y=64; g.holdT=0; g.holdI=1; g.syncBall(); g.tackleGrace=30; g.kick(0,1,110,64,4.5f); g.kickKind=2;
  for(int i=0;i<60&&g.goalTimer==0;i++) g.update();
  printf("goal mask=%d (expect 4 cheer) score=%d\n",g.sndMask,g.score[0]); g.sndMask=0;
  for(int i=0;i<95;i++) g.update();
  printf("restart mask=%d (expect 1 whistle)\n",g.sndMask); g.sndMask=0;
  g.matchLeft=2; for(int i=0;i<10;i++) g.update();
  printf("end over=%d mask=%d (expect 2 fulltime)\n",g.over,g.sndMask);
}
