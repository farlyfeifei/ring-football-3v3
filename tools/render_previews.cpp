#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
static uint16_t fb[128*128];
void px_fill(int x,int y,int w,int h,uint16_t c){
  for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++)
    if(i>=0&&i<128&&j>=0&&j<128) fb[j*128+i]=c;
}
static void save(const char*n){
  FILE*f=fopen(n,"wb"); if(!f){ perror(n); return; }
  fprintf(f,"P6\n128 128\n255\n");
  for(int i=0;i<128*128;i++){
    uint16_t c=fb[i];
    unsigned char rgb[3]={(unsigned char)((c>>8)&0xF8),(unsigned char)((c>>3)&0xFC),(unsigned char)((c<<3)&0xF8)};
    fwrite(rgb,1,3,f);
  }
  fclose(f);
}
static void park(Game &g){
  // a lively mid-play look
  g.p[0][0].x=PX0+GK_GAP; g.p[0][0].y=64;
  g.p[1][0].x=PX1-GK_GAP; g.p[1][0].y=62;
  g.p[0][1].x=70; g.p[0][1].y=52; g.p[0][2].x=78; g.p[0][2].y=78;
  g.p[1][1].x=92; g.p[1][1].y=48; g.p[1][2].x=88; g.p[1][2].y=80;
  g.holdT=0; g.holdI=1; g.ctrl=1; g.syncBall();
  g.matchLeft=77*30; g.charges=3; g.lvlLabel=0; g.skillFlash=0; g.phase=2; g.over=false;
}
int main(){
  Game g;

  // 1. in-game pitch with score + timer
  g.init(777); g.setDiff(0); g.phase=2; g.restart();
  for(int i=0;i<80;i++) g.update();
  park(g); g.score[0]=1; g.score[1]=0; g.charges=2; g.matchLeft=77*30;
  g.render(); save("/tmp/pv/pitch.ppm");

  // 2. kickoff
  g.init(3); g.setDiff(0); g.phase=2; g.restart();
  g.matchLeft=90*30; g.charges=3; g.lvlLabel=0; g.skillFlash=0;
  g.render(); save("/tmp/pv/kickoff.ppm");

  // 3. GOAL
  g.init(5); g.phase=2; g.score[0]=1; g.score[1]=0; g.goalTimer=60; g.goalTeam=0;
  g.matchLeft=70*30; g.charges=2; g.lvlLabel=0; g.skillFlash=0; g.over=false;
  park(g); g.score[0]=1; g.goalTimer=60; g.goalTeam=0;
  g.render(); save("/tmp/pv/goal.ppm");

  // 4. FULL TIME
  g.init(1); g.phase=2; g.score[0]=2; g.score[1]=1; g.over=true; g.skillFlash=0;
  g.render(); save("/tmp/pv/fulltime.ppm");

  // 5-7. difficulty select
  for(int d=0;d<3;d++){
    Game m; m.init(1); m.toMenu(); m.phase=0; m.menuSel=d; m.render();
    char n[64]; snprintf(n,sizeof n,"/tmp/pv/level_%d.ppm",d); save(n);
  }

  // 8-10. skill cards
  for(int k=0;k<3;k++){
    Game m; m.init(1); m.phase=1; m.menuSel=k; m.audioOK=true; m.micLevel=0.35f; m.blowFlash=0;
    m.render();
    char n[64]; snprintf(n,sizeof n,"/tmp/pv/skill_%d.ppm",k); save(n);
  }

  // 11. blow meter + BLOW!
  { Game m; m.init(1); m.phase=1; m.menuSel=0; m.audioOK=true; m.micLevel=0.92f; m.blowFlash=20;
    m.render(); save("/tmp/pv/blow.ppm"); }

  // 12. NO SKILL
  { Game s; s.init(4); s.setDiff(0); s.phase=2; s.restart();
    park(s); s.charges=0; s.flashKind=5; s.skillFlash=28; s.matchLeft=50*30; s.lvlLabel=0;
    s.render(); save("/tmp/pv/no_skill.ppm"); }

  // 13. Keeper Roar effect (blue in corners)
  { Game r; r.init(4); r.setDiff(0); r.phase=2; r.restart();
    r.skill=2; r.holdT=0; r.holdI=1; r.p[0][1].x=70; r.p[0][1].y=60; r.syncBall();
    r.skillBlow();
    for(int i=0;i<50;i++){ r.p[0][1].x=70; r.p[0][1].y=60; r.update(); r.holdT=0; r.holdI=1; r.syncBall(); }
    r.matchLeft=55*30; r.lvlLabel=0; r.skillFlash=0; r.charges=2;
    r.render(); save("/tmp/pv/roar_effect.ppm"); }

  // 14. stagger after steal (no teleport, loser walking back)
  { Game s; s.init(9); s.setDiff(0); s.phase=2; s.restart();
    s.p[0][1].x=64; s.p[0][1].y=64; s.p[1][1].x=68; s.p[1][1].y=64;
    s.p[0][2].x=50; s.p[0][2].y=80; s.p[1][2].x=90; s.p[1][2].y=80;
    s.holdT=1; s.holdI=1; s.ctrl=1; s.tackleGrace=0; s.syncBall();
    s.stealTo(0,1); s.ctrl=1;
    for(int i=0;i<8;i++) s.update();
    s.matchLeft=62*30; s.charges=3; s.lvlLabel=0; s.skillFlash=0;
    s.render(); save("/tmp/pv/stagger.ppm"); }

  // 15. kickoff with level label
  { Game k; k.init(2); k.setDiff(1); k.phase=2; k.restart();
    k.lvlLabel=40; k.matchLeft=90*30; k.render(); save("/tmp/pv/kickoff_label.ppm"); }

  // 16. double-click back pass: ball rolling to our own keeper
  { Game s; s.init(11); s.setDiff(0); s.phase=2; s.restart();
    park(s); s.p[0][1].x=46; s.p[0][1].y=58; s.p[1][1].x=52; s.p[1][1].y=52; s.p[1][2].x=70; s.p[1][2].y=78;
    s.holdT=0; s.holdI=1; s.syncBall(); s.tackleGrace=30;
    s.userClick(3);
    for(int i=0;i<4;i++){ s.update(); }
    s.matchLeft=48*30; s.lvlLabel=0; s.skillFlash=0; s.charges=3;
    s.render(); save("/tmp/pv/back_pass.ppm"); }

  // gameplay GIF: find a stretch that ends in a red goal (sim bot, Rookie)
  for(int seed=2026; seed<2400; seed++){
    Game s; s.init(seed); s.setDiff(0); s.phase=2; s.restart();
    int goalAt=-1, lastAct=0, redStart=0, prev=s.holdT;
    static uint16_t frames[200][128*128]; int nf=0;
    for(int i=0;i<30*14;i++){
      if(s.goalTimer==0){
        if(s.holdT!=0){ float tx=s.holdT==1?s.p[1][s.holdI].x:s.bx, ty=s.holdT==1?s.p[1][s.holdI].y:s.by;
          s.ctrl=s.dist(s.p[0][1].x,s.p[0][1].y,tx,ty)<=s.dist(s.p[0][2].x,s.p[0][2].y,tx,ty)?1:2; s.userHold=true; }
        else { s.userHold=false; int held=s.frame-redStart;
          if(s.holdI!=0 && held>12 && (int)s.frame-lastAct>9){ float sx=s.p[0][s.holdI].x, sy=s.p[0][s.holdI].y; float x=s.xG(0,sx,sy); float pv; int mt=s.bestPass(0,s.holdI,false,pv); float nd=s.markedBy(0,sx,sy);
            if(x>=0.22f){ s.userClick(2); lastAct=s.frame; } else if(mt>=0 && pv>0.10f && (nd<9||held>50)){ s.userClick(1); lastAct=s.frame; } } }
      }
      s.update();
      if(prev!=0&&s.holdT==0) redStart=s.frame; prev=s.holdT;
      if((i%2)==0){ s.lvlLabel=0; s.render(); memcpy(frames[nf%200],fb,sizeof fb); nf++; }
      if(s.goalTimer>0 && s.goalTeam==0 && goalAt<0) goalAt=nf;
      if(goalAt>=0 && nf>=goalAt+18) break;
    }
    if(goalAt>=60){
      int start=nf-80; if(start<0) start=0; int n=0;
      for(int k=start;k<nf;k++){ memcpy(fb,frames[k%200],sizeof fb); char nbuf[64]; snprintf(nbuf,sizeof nbuf,"/tmp/pv/gif/f%03d.ppm",n++); save(nbuf); }
      printf("gif seed %d frames %d\n",seed,n); break;
    }
  }
  printf("previews written\n");
}
