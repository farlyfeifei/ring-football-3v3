#include <stdio.h>
#include <stdlib.h>
#include "game.h"
static uint16_t fb[128*128];
void px_fill(int x,int y,int w,int h,uint16_t c){ for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++) if(i>=0&&i<128&&j>=0&&j<128) fb[j*128+i]=c; }
static void save(const char*n){ FILE*f=fopen(n,"wb"); fprintf(f,"P6\n128 128\n255\n"); for(int i=0;i<128*128;i++){ uint16_t c=fb[i]; unsigned char rgb[3]={(unsigned char)((c>>8)&0xF8),(unsigned char)((c>>3)&0xFC),(unsigned char)((c<<3)&0xF8)}; fwrite(rgb,1,3,f);} fclose(f);}
int main(){
  Game g; g.init(777);
  for(int i=0;i<150;i++){ if(i==40) g.userClick(1); if(i==90) g.userClick(2); g.update(); }
  g.matchLeft = 77*30; g.charges=3; g.lvlLabel=0; g.render(); save("/tmp/frame.ppm");
  Game h; h.init(5); h.score[0]=1; h.goalTimer=60; h.goalTeam=0; h.matchLeft=70*30; h.charges=2; h.lvlLabel=0; h.render(); save("/tmp/goal.ppm");
  Game f; f.init(1); f.score[0]=2; f.score[1]=1; f.over=true; f.render(); save("/tmp/fulltime.ppm");
  Game m0; m0.init(1); m0.toMenu(); m0.menuSel=1; m0.render(); save("/tmp/menu_level.ppm");
  Game m1; m1.init(1); m1.phase=1; m1.menuSel=1; m1.audioOK=true; m1.micLevel=0.45f; m1.render(); save("/tmp/menu_skill.ppm");
  Game m2; m2.init(1); m2.phase=1; m2.menuSel=2; m2.audioOK=false; m2.render(); save("/tmp/menu_skill_nomic.ppm");
  Game s; s.init(3); s.setDiff(2); s.skill=0; s.holdT=0; s.holdI=1; s.p[0][1].x=70; s.p[0][1].y=60; s.syncBall(); s.skillBlow();
  for(int i=0;i<2;i++) s.update(); s.matchLeft=60*30; s.lvlLabel=0; s.render(); save("/tmp/skill_fire.ppm");
  Game r; r.init(4); r.skill=2; r.holdT=0; r.holdI=1; r.p[0][1].x=70; r.p[0][1].y=60; r.syncBall(); r.skillBlow();
  for(int i=0;i<40;i++){ r.p[0][1].x=70; r.p[0][1].y=60; r.update(); r.holdT=0; r.holdI=1; r.syncBall(); } r.matchLeft=55*30; r.render(); save("/tmp/roar.ppm");
}
