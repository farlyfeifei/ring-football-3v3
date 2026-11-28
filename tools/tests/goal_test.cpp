#include <stdio.h>
#include <math.h>
#include "game.h"
void px_fill(int,int,int,int,uint16_t){}
static void park(Game&s){ for(int t=0;t<2;t++){ s.p[t][1].x=40+t*48; s.p[t][1].y=PY0+2; s.p[t][2].x=40+t*48; s.p[t][2].y=PY1-2; for(int i=1;i<3;i++){s.p[t][i].stun=999;} } }
static void noGK(Game&s){ for(int t=0;t<2;t++){ s.p[t][0].x=64; s.p[t][0].y=-50; } }
// 0 goal 1 gk save 2 other
int fire(Game&s,int t,float sx,float sy,bool gk,bool useDoShoot,float tx,float ty,int*onT){
  park(s); s.p[t][1].x=sx; s.p[t][1].y=sy; s.p[t][1].stun=0; s.p[t][1].tx=sx; s.p[t][1].ty=sy;
  s.holdT=t; s.holdI=1; s.syncBall(); s.tackleGrace=99; s.goalTimer=0;
  int sc=s.score[t];
  if(useDoShoot){ int o=s.stOn[t]; s.doShoot(t); *onT=s.stOn[t]>o; }
  else { s.kick(t,1,tx,ty,s.shotSpeed(t)); s.kickKind=2; }
  for(int f=0;f<120;f++){
    if(!gk) noGK(s);
    s.p[t][1].x=64; s.p[t][1].y=PY0+2; s.p[t][1].stun=999; // shooter out of the way (top touchline)
    s.update();
    if(s.score[t]>sc) return 0;
    if(s.holdT==1-t && s.holdI==0) return 1;
    if(s.holdT>=0) return 2;
    if(fabsf(s.bvx)<0.05f&&fabsf(s.bvy)<0.05f) return 2;
  }
  return 2;
}
int main(){
  printf("== no keeper: 200 deterministic on-target shots per side, per difficulty ==\n");
  for(int d=0;d<3;d++) for(int t=0;t<2;t++){
    int g=0;
    for(int i=0;i<200;i++){
      Game s; s.init(100+i); s.setDiff(d); s.phase=2; s.restart(); s.goalTimer=0; s.matchLeft=99999;
      float sx = t==0? 60+(i%10)*4.5f : 68-(i%10)*4.5f;  // 60..100 / 68..28
      float sy = PY0+4+ (i*7)%(PY1-PY0-8);
      float tx = t==0? PX1 : PX0;   // on-target = crosses the goal LINE inside the posts
      float ty = GY0+0.6f + (i*11%100)/100.f*(GY1-GY0-1.2f);  // anywhere inside posts
      int o; int r=fire(s,t,sx,sy,false,false,tx,ty,&o); g += r==0;
      if(r!=0 && d==0) printf("    FAIL t=%d from(%.1f,%.1f) to(%.1f,%.1f) end ball(%.1f,%.1f) v(%.2f,%.2f) hold=%d/%d\n",t,sx,sy,tx,ty,s.bx,s.by,s.bvx,s.bvy,s.holdT,s.holdI);
    }
    printf("  diff %d %s shots: goals %d/200 = %.1f%%\n", d, t==0?"RED ":"BLUE", g, g/2.0);
  }
  printf("== with keeper: on-target doShoot from front & mid third, per difficulty ==\n");
  for(int d=0;d<3;d++) for(int t=0;t<2;t++){
    int n=0,g=0,sv=0,ot=0; double xg=0;
    for(int i=0;i<400;i++){
      Game s; s.init(900+i); s.setDiff(d); s.phase=2; s.restart(); s.goalTimer=0; s.matchLeft=99999;
      int k=i%2; // 0 front third, 1 mid third
      float dx = k==0? 10+(i%7)*3 : 34+(i%9)*3;
      float sx = t==0? PX1-dx : PX0+dx;
      float sy = 44+(i*5)%40;
      park(s);
      s.p[1-t][0].y = 64 + ((i*3)%13-6); s.p[1-t][0].ty=s.p[1-t][0].y;
      s.p[t][1].x=sx; s.p[t][1].y=sy;
      // model's prediction (before kick)
      s.holdT=t; s.holdI=1;
      float pk=s.pBeatKeeper(t,sx,sy,s.aimY(t));
      int on; int r=fire(s,t,sx,sy,true,true,0,0,&on);
      if(!on) continue;
      n++; ot++; xg+=pk; if(r==0) g++; if(r==1) sv++;
    }
    printf("  diff %d %s shooting at %s GK: on-target n=%d  goals %.0f%%  saves %.0f%%  (model P(beat GK) %.0f%%)\n",
      d, t==0?"RED ":"BLUE", t==0?"BLUE":"RED ", n, 100.*g/n, 100.*sv/n, 100.*xg/n);
  }
}
