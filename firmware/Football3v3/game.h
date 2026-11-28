// 3v3 pixel football - portable game logic + renderer (only needs px_fill()).
#pragma once
#include <stdint.h>
#include <math.h>
#include "sound.h"

void px_fill(int x, int y, int w, int h, uint16_t c);  // provided by platform

static inline uint16_t C565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
#define COL_BLACK  C565(0,0,0)
#define COL_WHITE  C565(255,255,255)
#define COL_GRASS1 C565(34,139,34)
#define COL_GRASS2 C565(46,160,46)
#define COL_RED    C565(255,40,40)
#define COL_BLUE   C565(60,110,255)
#define COL_YELLOW C565(255,230,0)
#define COL_NET    C565(150,150,150)

// pitch geometry (screen coords, 128x128 round screen, keep inside r<=64)
enum { PX0 = 18, PX1 = 110, PY0 = 28, PY1 = 100 };
enum { GY0 = 51, GY1 = 77 };
enum { GOAL_D = 4 };
// Goal ZONE (the net, behind the goal line): right x=PX1+1..PX1+GOAL_D (111..114),
// left x=PX0-GOAL_D..PX0-1 (14..17), y=GY0..GY1. Goal LINE is x=PX1 (110) / x=PX0 (18).
enum { GK_GAP = 4 };          // keepers stand this many px in front of the goal line
enum { SPR_PLAYER = 3, SPR_BALL = 2 };
#define SHOT_FRICTION 0.993f        // shots roll on (passes/loose balls use 0.985)
enum { MATCH_FRAMES = 90 * 30 };   // 90s at 30 fps
enum { GOAL_PAUSE = 90 };          // 3s at 30 fps

static uint32_t rng_s = 12345;
static inline uint32_t rnd() { rng_s ^= rng_s << 13; rng_s ^= rng_s >> 17; rng_s ^= rng_s << 5; return rng_s; }
static inline float frnd(float a, float b) { return a + (b - a) * ((rnd() & 0xFFFF) / 65535.0f); }

struct Player { float x, y, tx, ty; int retarget; int stun; int burst; float bdx, bdy; };

struct Game {
  Player p[2][3];      // [team][0=GK,1,2]; team0 = red (user, attacks right), team1 = blue
  float bx, by, bvx, bvy;
  int holdT, holdI;    // holder team/index, -1 = free ball
  int kickT, kickI, kickCool;
  int tackleGrace;
  int aiTimer;
  int score[2];
  int goalTimer;
  int goalTeam;
  uint32_t frame;
  bool userHold = false;   // defense long-press: controlled red chases carrier/ball
  int ctrl = 1;            // controlled red player (outfield 1/2 on defense; holder on attack)
  int matchLeft = MATCH_FRAMES;
  bool over = false;
  int blueReact = 24;      // frames before blue starts pressing after red gains the ball
  int gkReact[2] = {0, 0}; // opponent GK reaction delay after a shot
  // ---- menus / difficulty / skills ----
  int phase = 2;           // 0 = level select, 1 = skill select, 2 = playing
  int menuSel = 0;
  int diff = 0;            // 0 Rookie, 1 Pro, 2 Legend
  float M = 1.5f;          // blue AI multiplier (1.5 / 1.8 / 2.16 vs original Rookie)
  int statPass = 0, statShot = 0; // blue pass/shot counters (for sims)
  int skill = 0;           // 0 power shot, 1 power steal, 2 keeper roar
  int charges = 3;
  int skillFlash = 0, flashKind = 0;   // flashKind: 1..3 fired skill, 4 = wasted (MISS)
  int roar = 0, dash = 0, dashI = 1, ghost = 0, lvlLabel = 0;
  bool audioOK = false;    // set by platform
  bool debugGoal = false;  // highlight the goal ZONE rectangles
  float micLevel = 0.f;    // 0..1 for the UI bar (platform)
  int blowFlash = 0;       // menu feedback when a blow is detected
  float trx[3] = {0,0,0}, try_[3] = {0,0,0};
  // ---- v0.6 stats (both teams) ----
  mutable float lastMargin = 0, lastDx = 0;   // keeper-model debug (host fitting)
  int sndMask = 0;            // pending sound effects (SND_*), consumed by the platform
  int exitFlash = 0;          // v0.8: brief EXIT banner, then back to the level menu
  int recvT = -1, recvI = 0;  // Simple Soccer ReceiveBall: intended pass receiver
  int kickKind = 0;        // last kick: 0 none, 1 pass, 2 shot, 3 back-pass to GK
  int stShots[2] = {0,0}, stOn[2] = {0,0}, stSaves[2] = {0,0}, stPassAtt[2] = {0,0}, stPassOK[2] = {0,0}, stBack = 0;
  float stXG[2] = {0,0};

  void kickoff(int team) {
    for (int t = 0; t < 2; t++) {
      float s = t == 0 ? 1.f : -1.f;
      float gx = t == 0 ? PX0 + GK_GAP : PX1 - GK_GAP;
      p[t][0] = {gx, 64, gx, 64, 0, 0};
      p[t][1] = {64 - s * 20, 52, 64 - s * 20, 52, 0, 0};
      p[t][2] = {64 - s * 20, 76, 64 - s * 20, 76, 0, 0};
    }
    p[team][1].x = p[team][1].tx = 64 - (team == 0 ? 3 : -3);
    p[team][1].y = p[team][1].ty = 64;
    holdT = team; holdI = 1;
    bvx = bvy = 0; kickCool = 0; kickT = -1; kickI = 0;
    if (phase == 2) sndMask |= SND_WHISTLE;     // referee whistle: kickoff / restart after a goal
    tackleGrace = 30; aiTimer = (team == 1) ? (int)(8.f / M + 0.5f) : 40; roar = 0; dash = 0; ghost = 0;
    if (team == 0) { ctrl = 1; blueReact = reactFrames(); }
    syncBall();
  }
  int reactFrames() const { int f = (int)(24.0f / M + 0.5f); return f < 1 ? 1 : f; }
  // v0.7: every blue ability driven by the difficulty factor is 20% lower than v0.6
  //       (M: speed, reaction, decision timers; abil(): accuracy, power, keeper reach).
  static constexpr float DIFF_SCALE = 0.8f;
#ifndef KE0
#define KE0 0.70f
#define KE1 1.10f
#define KE2 1.12f
#endif
#ifndef RED_AIM
#define RED_AIM 1.0f
#endif
  void setDiff(int d) { diff = d; M = DIFF_SCALE * (d == 0 ? 1.5f : (d == 1 ? 1.8f : 2.16f)); }
  // Ability: difficulty scales ALL blue abilities proportionally (speed, reaction,
  // shot accuracy/power, pass accuracy/speed, keeper reach). Red is fixed at 1.0.
  float abil(int t) const { return t == 1 ? DIFF_SCALE * powf(M / (DIFF_SCALE * 1.8f), 0.75f) : 1.0f; }  // one factor for every blue ability: v0.7 Rookie .70, Pro .80, Legend .92 (v0.6: .87/1.0/1.15)
  float shotSpeed(int t) const { return t == 1 ? 4.0f * abil(1) : 4.2f; }
  float passSpeed(int t) const { return t == 1 ? 3.9f * abil(1) : 3.6f; }
  // v0.7 red shot assist: calibrated so red goals-per-shot are ~1.5x v0.6 at every level
  // (the blue keeper is a little slower against RED shots; red aim is slightly truer).
  float keeperEase() const { return diff == 0 ? KE0 : (diff == 1 ? KE1 : KE2); }
  float gkDive(int t) const { return t == 1 ? 1.90f * abil(1) * keeperEase() : 1.90f; }
  float gkWalk(int t) const { return t == 1 ? 0.70f * abil(1) : 0.70f; }
  float bspd(float base) { float v = base * M; return v > 0.9f ? 0.9f : v; }  // never beat red's 0.9 sprint
  void restart() {
    score[0] = score[1] = 0; goalTimer = 0; over = false;
    matchLeft = MATCH_FRAMES; frame = 0; userHold = false; ctrl = 1;
    charges = 3; skillFlash = 0; lvlLabel = 75; statPass = 0; statShot = 0;
    for (int t = 0; t < 2; t++) { stShots[t] = stOn[t] = stSaves[t] = stPassAtt[t] = stPassOK[t] = 0; stXG[t] = 0; } stBack = 0; kickKind = 0;
    kickoff(0);
  }
  void toMenu() { over = false; phase = 0; menuSel = diff; userHold = false; sndMask = 0; exitFlash = 0; dash = 0; }
  void startMatch() { phase = 2; restart(); }
  // menu input: ev 1 = click (cycle), 2 = long press (confirm)
  void menuEvent(int ev) {
    if (ev == 1) menuSel = (menuSel + 1) % 3;
    else if (ev == 2) {
      if (phase == 0) { setDiff(menuSel); phase = 1; menuSel = skill; }
      else if (phase == 1) { skill = menuSel; startMatch(); }
    }
  }
  void init(int seed) { rng_s = seed ? seed : 12345; restart(); }
  void syncBall() {
    if (holdT < 0) return;
    float dir = holdT == 0 ? 1.f : -1.f;
    bx = p[holdT][holdI].x + dir * 3; by = p[holdT][holdI].y;
  }
  static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
  // segment (x0,y0)->(x1,y1) crosses vertical goal line x=lineX inside [yLo,yHi]
  static bool inGoalZone(float x, float y, bool right) {
    if (y < (float)GY0 || y > (float)GY1) return false;
    if (right) return x >= (float)PX1 && x <= (float)(PX1 + GOAL_D);
    return         x <= (float)PX0 && x >= (float)(PX0 - GOAL_D);
  }
  static bool segmentCrossesGoal(float x0, float y0, float x1, float y1,
                                 float lineX, float yLo, float yHi, bool intoRight) {
    auto inY = [&](float y) { return y >= yLo && y <= yHi; };
    bool past0 = intoRight ? (x0 >= lineX) : (x0 <= lineX);
    if (past0 && inY(y0)) return true;
    float dx = x1 - x0;
    if (fabsf(dx) < 1e-6f) return past0 && (inY(y0) || inY(y1));
    float t = (lineX - x0) / dx;
    if (t < 0.f || t > 1.f) {
      bool past1 = intoRight ? (x1 >= lineX) : (x1 <= lineX);
      return past0 && past1 && inY(y1);
    }
    if (intoRight && dx < 0) return false;
    if (!intoRight && dx > 0) return false;
    float y = y0 + t * (y1 - y0);
    return inY(y);
  }
  static bool shotIsGoal(float x0, float y0, float x1, float y1, bool right) {
    if (inGoalZone(x0, y0, right) || inGoalZone(x1, y1, right)) return true;
    return segmentCrossesGoal(x0, y0, x1, y1, right ? (float)PX1 : (float)PX0,
                              (float)GY0, (float)GY1, right);
  }
  // Pixel-accurate overlap of the drawn sprites (player 3x3, ball 2x2). No extra radius.
  static bool spriteHit(float px, float py, int pw, float qx, float qy, int qw) {
    int px0 = (int)(px + 0.5f) - pw / 2, py0 = (int)(py + 0.5f) - pw / 2;
    int qx0 = (int)(qx + 0.5f) - qw / 2, qy0 = (int)(qy + 0.5f) - qw / 2;
    return px0 < qx0 + qw && qx0 < px0 + pw && py0 < qy0 + qw && qy0 < py0 + pw;
  }
  float dist(float ax, float ay, float bx_, float by_) const { float dx = ax - bx_, dy = ay - by_; return sqrtf(dx * dx + dy * dy); }

  void kick(int t, int i, float tx, float ty, float speed) {
    float dx = tx - p[t][i].x, dy = ty - p[t][i].y;
    float d = sqrtf(dx * dx + dy * dy); if (d < 0.01f) { dx = t == 0 ? 1 : -1; dy = 0; d = 1; }
    bvx = dx / d * speed; bvy = dy / d * speed;
    bx = p[t][i].x + dx / d * 4; by = p[t][i].y + dy / d * 4;
    holdT = -1; kickT = t; kickI = i; kickCool = 14; kickKind = 0; recvT = -1;
    gkReact[1 - t] = (t == 0) ? (int)(3.0f / abil(1) + 0.5f) : 3;   // keeper reaction frames
  }
  int nearestMate(int t, int from) {
    int best = -1; float bd = 1e9;
    for (int i = 0; i < 3; i++) if (i != from) {
      float d = dist(p[t][i].x, p[t][i].y, p[t][from].x, p[t][from].y);
      if (i == 0) d += 30;
      if (d < bd) { bd = d; best = i; }
    }
    return best;
  }
  // ---------------------------------------------------------------------------
  // Soccer AI design notes (ideas only; no third-party source was copied):
  // * Player/team states and support-spot scoring after Mat Buckland,
  //   "Programming Game AI by Example" ch.4 Simple Soccer
  //   (http://www.ai-junkie.com/books/toc_pgaibe.html). The original book
  //   demo has no clear OSS license, so this is a clean-room reimplementation
  //   of the published design: ChaseBall, Dribble, KickBall, SupportAttacker,
  //   ReturnToHomeRegion; team Attacking/Defending; a small support-spot grid
  //   scored by pass-safety, shot/advance value, distance-to-carrier and space.
  // * Home-region / formation positions inspired by HELIOS Base (MIT),
  //   https://github.com/helios-base/helios-base
  // * High-level action vocabulary (dribble / short pass / shoot) compared
  //   with Google Research Football (Apache-2.0),
  //   https://github.com/google-research/football
  // ---------------------------------------------------------------------------
  // defensive spot for outfield player i of team t: between the ball and own goal
  void defSpot(int t, int i, float &tx, float &ty) {
    float gx = (t == 0) ? PX0 : PX1;
    float rx = (holdT >= 0) ? p[holdT][holdI].x : bx, ry = (holdT >= 0) ? p[holdT][holdI].y : by;
    tx = gx + (rx - gx) * 0.45f;
    ty = 64 + (ry - 64) * 0.5f + (i == 1 ? -9.f : 9.f);
    tx = clampf(tx, PX0 + 4, PX1 - 4); ty = clampf(ty, PY0 + 4, PY1 - 4);
  }
  // formation home region (HELIOS-style). atk=true shifts the line toward the opponent goal.
  void homeRegion(int t, int i, bool atk, float &tx, float &ty) {
    float mid = 64.f, ballx = (holdT >= 0) ? p[holdT][holdI].x : bx, bally = (holdT >= 0) ? p[holdT][holdI].y : by;
    float x = atk ? (t == 0 ? mid + 10.f : mid - 10.f) : (t == 0 ? mid - 16.f : mid + 16.f);
    x += (ballx - mid) * 0.18f;
    tx = clampf(x, PX0 + 8, PX1 - 8);
    ty = clampf((i == 1 ? PY0 + 14.f : PY1 - 14.f) + (bally - 64.f) * 0.22f, PY0 + 5, PY1 - 5);
  }
  // Simple Soccer support-spot calculator: sample a small grid ahead of the
  // attacker and pick the highest-scoring safe, advanced, spacious target.
  void bestSupportSpot(int t, int from, float &ox, float &oy) {
    float cx = p[t][from].x, cy = p[t][from].y;
    float best = -1e9f;
    ox = clampf(cx + (t == 0 ? 16.f : -16.f), PX0 + 6, PX1 - 6);
    oy = cy;
    for (int gx = 0; gx < 4; gx++) for (int gy = 0; gy < 3; gy++) {
      float x = cx + (t == 0 ? (10.f + gx * 8.f) : -(10.f + gx * 8.f));
      float y = (PY0 + 8) + gy * ((PY1 - PY0 - 16) / 2.f);
      x = clampf(x, PX0 + 6, PX1 - 6); y = clampf(y, PY0 + 5, PY1 - 5);
      if (t == 0 && x < cx - 4) continue;
      if (t == 1 && x > cx + 4) continue;
      float d = dist(cx, cy, x, y);
      float score = 0.f;
      score += (t == 0 ? (x - cx) : (cx - x)) * 0.85f;          // advance
      score += 12.f - fabsf(d - 20.f);                          // sweet pass distance ~20px
      score += laneOpen(t, cx, cy, x, y, 6.f) ? 18.f : -12.f;   // can we pass there?
      score += markedBy(t, x, y) * 0.9f;                        // space from opponents
      if ((t == 0 && x > PX1 - 40) || (t == 1 && x < PX0 + 40)) score += 6.f; // shooting range
      if (score > best) { best = score; ox = x; oy = y; }
    }
  }
  // possession change by contact: no teleport. Loser staggers (slow walk back to defend),
  // new carrier gets a short burst away and steal immunity.
  void stealTo(int nt, int ni) {
    int ot = holdT, oi = holdI;
    Player &loser = p[ot][oi], &thief = p[nt][ni];
    float dx = thief.x - loser.x, dy = thief.y - loser.y;
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 0.01f) { dx = (nt == 0 ? 1.f : -1.f); dy = 0; d = 1; }
    thief.bdx = dx / d; thief.bdy = dy / d; thief.burst = 12;
    loser.stun = 18;          // 0.6s stagger: ~30% speed, cannot steal or chase
    holdT = nt; holdI = ni;
    tackleGrace = 24;         // 0.8s: new carrier immune
    aiTimer = (nt == 1) ? (int)(4.f / M + 0.5f) : (35 + rnd() % 40);
    kickCool = 0;
    syncBall();
  }
  float markedBy(int t, float x, float y) const {
    float m = 99.f;
    for (int r = 0; r < 3; r++) { float d = dist(x, y, p[1-t][r].x, p[1-t][r].y); if (d < m) m = d; }
    return m;
  }
  bool laneOpen(int t, float x0, float y0, float x1, float y1, float rad) const {
    for (int s = 1; s <= 4; s++) {
      float u = s / 5.f, x = x0 + (x1 - x0) * u, y = y0 + (y1 - y0) * u;
      for (int r = 1; r < 3; r++) if (dist(x, y, p[1-t][r].x, p[1-t][r].y) < rad) return false;
    }
    return true;
  }

  // ===========================================================================
  // Layered shot (xG) and pass models. Clean-room, ideas only:
  //  * Buckland "Simple Soccer": a shot is attempted only if a random target
  //    in the mouth is reachable and not intercepted; passes are tested for
  //    "safe from interception" by comparing ball and opponent arrival times.
  //  * HELIOS Base (MIT): candidate-action generation + evaluation (field
  //    evaluator: value grows near the opponent goal / in the shooting area).
  //  * Google Research Football (Apache-2.0): action set short pass / long
  //    pass / shot / dribble scored by expected outcome.
  // xG = P(on target | zone, angle, ability) * P(not blocked) * P(beats keeper)
  // ===========================================================================
  float goalLineX(int t) const { return t == 0 ? (float)PX1 : (float)PX0; }
  // zone layer: back / middle / front third of the pitch from the shooter's view
  int shotZone(int t, float sx) const {
    float d = fabsf(goalLineX(t) - sx), L = (float)(PX1 - PX0);
    return d < L / 3.f ? 2 : (d < 2.f * L / 3.f ? 1 : 0);   // 2 front, 1 mid, 0 back
  }
  float zoneBase(int z) const { return z == 2 ? 0.62f : (z == 1 ? 0.38f : 0.14f); }
  // angle layer: visible opening of the mouth (radians) normalised
  float angleFactor(int t, float sx, float sy) const {
    float d = fabsf(goalLineX(t) - sx); if (d < 2.f) d = 2.f;
    float a = fabsf(atan2f((float)GY1 - sy, d) - atan2f((float)GY0 - sy, d));
    return clampf(a / 0.85f, 0.15f, 1.f);
  }
  float pOnTarget(int t, float sx, float sy) const {
    return clampf(zoneBase(shotZone(t, sx)) * angleFactor(t, sx, sy) * abil(t) * (t == 0 ? RED_AIM : 1.f), 0.04f, 0.96f);
  }
  // keeper layer: the far corner we would aim at
  // aim at whichever corner the keeper is least likely to reach from here
  float aimY(int t) const {
    float lo = (float)GY0 + 2.5f, hi = (float)GY1 - 2.5f;
    int h = holdT == t && holdI >= 0 ? holdI : 1;
    float sx = p[t][h].x, sy = p[t][h].y;
    return pBeatKeeper(t, sx, sy, lo) >= pBeatKeeper(t, sx, sy, hi) ? lo : hi;
  }
  float pBeatKeeper(int t, float sx, float sy, float ty) const {
    const Player &g = p[1 - t][0];
    float dx = fabsf(g.x - sx) - 2.5f; if (dx < 1.f) dx = 1.f;   // sprites touch 2.5px early
    // flight time with the real rolling friction (v *= SHOT_FRICTION per frame)
    float q = 1.f - dx * (1.f - SHOT_FRICTION) / shotSpeed(t);
    float frames = q > 0.05f ? logf(q) / logf(SHOT_FRICTION) : 200.f;
    int react = (t == 0) ? (int)(3.0f / abil(1) + 0.5f) : 3;
    float move = gkDive(1 - t) * (frames - react * 0.65f); if (move < 0) move = 0;
    float yAt = sy + (ty - sy) * (dx / (fabsf(goalLineX(t) - sx) + 0.001f));
    float need = fabsf(yAt - g.y) - 2.5f;               // sprite half (1.5) + ball half (1)
    lastMargin = need - move; lastDx = dx;
    // logistic fit on 2161 simulated on-target shots (tools/v06 fitdata): margin and distance
    float z = 1.93f + 0.105f * (need - move) - 0.139f * dx;
    return clampf(1.f / (1.f + expf(-z)), 0.03f, 0.97f);
  }
  // block layer: outfield opponents near the shot lane
  float pNotBlocked(int t, float sx, float sy, float tx, float ty) const {
    float keep = 1.f, lx = tx - sx, ly = ty - sy, L2 = lx * lx + ly * ly + 1e-3f;
    for (int r = 1; r < 3; r++) {
      const Player &o = p[1 - t][r];
      float u = ((o.x - sx) * lx + (o.y - sy) * ly) / L2;
      if (u > 1.f) continue;
      if (u < 0.f) u = 0.f;                          // a presser right at the shooter blocks too
      float ex = sx + lx * u - o.x, ey = sy + ly * u - o.y, e = sqrtf(ex * ex + ey * ey);
      float reach = 3.8f + 0.9f * 3.f * u;              // pickup radius + a few frames of movement
      keep *= 1.f - 0.9f * clampf(1.f - (e - reach) / 4.f, 0.f, 1.f);
    }
    return keep;
  }
  float xG(int t, float sx, float sy) const {
    float ty = aimY(t), tx = goalLineX(t);
    return pOnTarget(t, sx, sy) * pNotBlocked(t, sx, sy, tx, ty) * pBeatKeeper(t, sx, sy, ty);
  }
  // pass model: accuracy by distance * interception risk (arrival-time race)
  float pPassAcc(int t, float d) const { return clampf((1.02f - (d - 14.f) / 90.f) * (0.85f + 0.15f * abil(t)), 0.35f, 0.98f); }
  float pIntercept(int t, float sx, float sy, float tx, float ty) const {
    float lx = tx - sx, ly = ty - sy, L = sqrtf(lx * lx + ly * ly) + 1e-3f, safe = 1.f;
    for (int r = 0; r < 3; r++) {
      const Player &o = p[1 - t][r];
      float u = ((o.x - sx) * lx + (o.y - sy) * ly) / (L * L);
      if (u < 0.f || u > 1.05f) continue;
      float ex = sx + lx * u - o.x, ey = sy + ly * u - o.y, e = sqrtf(ex * ex + ey * ey);
      float tb = u * L / passSpeed(t);
      float os = (1 - t == 1) ? bspdc(0.35f) : 0.90f; if (r == 0) os = gkWalk(1 - t);
      float to = (e - 4.5f) / os; if (to < 0) to = 0;   // 3.8px pickup + ball half
      safe *= 1.f - clampf(0.5f + (tb - to) / 8.f, 0.f, 0.95f);
    }
    return 1.f - safe;
  }
  float pPass(int t, int from, int to) const {
    float sx = p[t][from].x, sy = p[t][from].y, tx = p[t][to].x, ty = p[t][to].y;
    float d = sqrtf((tx - sx) * (tx - sx) + (ty - sy) * (ty - sy));
    return pPassAcc(t, d) * (1.f - pIntercept(t, sx, sy, tx, ty));
  }
  // positional value (HELIOS-style field evaluator): threat from that spot
  float spotValue(int t, float x, float y) const {
    float adv = (t == 0) ? (x - PX0) : (PX1 - x);
    return 0.6f * xG(t, x, y) + 0.004f * adv;
  }
  float bspdc(float base) const { float v = base * M; return v > 0.9f ? 0.9f : v; }
  // best pass option; withGK lets the keeper be chosen (back pass)
  int bestPass(int t, int from, bool withGK, float &val) const {
    int best = -1; val = -1.f;
    for (int i = 0; i < 3; i++) if (i != from) {
      if (i == 0 && !withGK) continue;
      float v = pPass(t, from, i) * (0.12f + spotValue(t, p[t][i].x, p[t][i].y)) - (i == 0 ? 0.05f : 0.f);
      if (v > val) { val = v; best = i; }
    }
    return best;
  }
  int openMate(int t, int from) {
    int best = -1; float bs = -1e9f;
    for (int i = 0; i < 3; i++) if (i != from) {
      float mark = markedBy(t, p[t][i].x, p[t][i].y);
      if (mark < 8.f) continue;
      if (!laneOpen(t, p[t][from].x, p[t][from].y, p[t][i].x, p[t][i].y, 6.f)) continue;
      float adv = (t == 1) ? (p[t][from].x - p[t][i].x) : (p[t][i].x - p[t][from].x);
      if (i == 0) adv -= 22.f;
      float sc = adv + mark * 0.6f;
      if (sc > bs) { bs = sc; best = i; }
    }
    if (best < 0) return nearestMate(t, from);
    return best;
  }
  bool shootLaneClear(int t) {
    float gx = t == 0 ? (float)PX1 : (float)PX0;
    return laneOpen(t, p[t][holdI].x, p[t][holdI].y, gx, 64.f, 7.f);
  }
  // pass to teammate m (model decides accuracy; interception is physical)
  void passTo(int t, int m, int kind) {
    float sx = p[t][holdI].x, sy = p[t][holdI].y;
    float tx = p[t][m].x, ty = p[t][m].y;
    if (m != 0) { tx += (p[t][m].tx - p[t][m].x) * 0.35f; ty += (p[t][m].ty - p[t][m].y) * 0.35f; }  // lead runner
    float d = dist(sx, sy, tx, ty);
    float j = (frnd(0, 1) < pPassAcc(t, d)) ? 1.0f : 0.22f * d;     // accurate or mis-hit
    tx += frnd(-j, j); ty += frnd(-j, j);
    if (t == 1) statPass++;
    stPassAtt[t]++;
    if (kind == 3) stBack++;
    kick(t, holdI, tx, ty, passSpeed(t) * (d > 30.f ? 1.15f : 1.f));
    kickKind = kind; recvT = t; recvI = m;
  }
  void doPass(int t) {
    if (holdT != t) return;
    float v; int m = bestPass(t, holdI, false, v);
    if (m < 0) m = nearestMate(t, holdI);
    if (m < 0) return;
    passTo(t, m, 1);
  }
  void doBackPass(int t) {           // double-click: back pass to our own keeper
    if (holdT != t || holdI == 0) return;
    passTo(t, 0, 3);
  }
  void doShoot(int t) {
    if (holdT != t) return;
    float sx = p[t][holdI].x, sy = p[t][holdI].y;
    float x = xG(t, sx, sy);
    float lo = (float)GY0 + 2.5f, hi = (float)GY1 - 2.5f;
    float gx = goalLineX(t);              // aim point is ON the goal line (ball runs on into the net)
    float gy;
    bool on = frnd(0, 1) < pOnTarget(t, sx, sy);          // layer 1 decides on/off target
    if (on) gy = clampf(aimY(t) + frnd(-3.f, 3.f), lo, hi);  // inside the posts, far side
    else { float off = 2.f + frnd(0, 7.f); gy = (frnd(0, 1) < 0.5f) ? (GY0 - off) : (GY1 + off); }
    if (t == 1) statShot++;
    stShots[t]++; if (on) stOn[t]++; stXG[t] += x;
    kick(t, holdI, gx, gy, shotSpeed(t));                  // layers 2-3 (block, keeper) are physical
    kickKind = 2;
  }
  // ---------- skills (triggered by blowing into the mic) ----------
  void skillBlow() {
    if (phase != 2 || over || goalTimer > 0 || exitFlash > 0) return;
    if (charges <= 0) { flashKind = 5; skillFlash = 30; return; }   // ~1s "NO SKILL"
    charges--;
    bool ok = false;
    if (skill == 0 && holdT == 0) {                 // POWER SHOT (red has ball)
      ok = true;
      int i = holdI;
      bool goal = (rnd() % 100) < 70;
      float ty;
      if (goal) ty = GY0 + 4 + frnd(0, (float)(GY1 - GY0 - 8));
      else { float off = 5 + frnd(0, 9); ty = (rnd() & 1) ? (GY0 - off) : (GY1 + off); ty = clampf(ty, PY0 + 3, PY1 - 3); }
      float tx = PX1 + (goal ? GOAL_D - 1 : 1);
      float sp = 10.f;
      kick(0, i, tx, ty, sp);
      float d = dist(p[0][i].x, p[0][i].y, tx, ty);
      ghost = (int)(d / sp) + 3;       // ball cannot be touched in flight
      kickCool = ghost + 2;
    } else if (skill == 1 && holdT == 1) {          // POWER STEAL (blue has ball)
      ok = true;
      dashI = (ctrl == 1 || ctrl == 2) ? ctrl : 1;
      p[0][dashI].stun = 0;
      dash = 22;
    } else if (skill == 2 && holdT == 0) {          // KEEPER ROAR (red has ball)
      ok = true;
      roar = 90;
    }
    flashKind = ok ? skill + 1 : 4;
    skillFlash = 40;
  }
  void cycleCtrl() { ctrl = (ctrl == 1) ? 2 : 1; }
  void requestExit() {
    if (phase != 2 || exitFlash > 0 || over) return;
    userHold = false; dash = 0; roar = 0;
    exitFlash = 24;                              // ~0.8 s of EXIT, then toMenu()
  }
  // n=1 click (pass or switch), n=2 long-press shoot (attack only),
  // n=3 double-click back pass, n=4 triple-click exit to the level menu
  void userClick(int n) {
    if (n == 4) { requestExit(); return; }
    if (exitFlash > 0) return;
    if (over) { restart(); return; }
    if (goalTimer > 0) return;
    if (n == 1) {
      if (holdT == 0) doPass(0);
      else cycleCtrl();
    } else if (n == 2) {
      if (holdT == 0) doShoot(0);
    } else if (n == 3) {
      if (holdT == 0 && holdI != 0) doBackPass(0);   // double-click: back pass to our keeper
      else if (holdT == 0) doPass(0);
    }
  }

  void movePlayer(Player &q, float speed) {
    float dx = q.tx - q.x, dy = q.ty - q.y; float d = sqrtf(dx * dx + dy * dy);
    if (d > speed) { q.x += dx / d * speed; q.y += dy / d * speed; } else { q.x = q.tx; q.y = q.ty; }
    q.x = clampf(q.x, PX0 + 2, PX1 - 2); q.y = clampf(q.y, PY0 + 2, PY1 - 2);
  }

  void update() {
    frame++;
    if (blowFlash > 0) blowFlash--;
    if (exitFlash > 0) { if (--exitFlash == 0) toMenu(); return; }
    if (phase != 2) return;
    if (over) return;
    if (goalTimer > 0) {
      if (--goalTimer == 0) {
        if (matchLeft <= 0) { over = true; sndMask |= SND_FULLTIME; }
        else kickoff(1 - goalTeam);   // conceded team kicks off from center
      }
      return;
    }
    if (matchLeft > 0) matchLeft--;
    else { over = true; sndMask |= SND_FULLTIME; return; }
    if (skillFlash > 0) skillFlash--;
    if (lvlLabel > 0) lvlLabel--;
    if (holdT == 1 && roar > 0) roar = 0;   // blue recovered the ball
    else if (roar > 0) roar--;

    // marker: on attack follow the holder; on defense keep the user's selection (outfield only)
    if (holdT == 0) ctrl = holdI;
    else if (ctrl == 0) ctrl = 1;

    if (holdT != 0) blueReact = reactFrames();
    else if (blueReact > 0) blueReact--;

    // --- power steal dash ---
    if (dash > 0) {
      if (holdT != 1) dash = 0;
      else {
        Player &d = p[0][dashI]; Player &c = p[1][holdI];
        d.stun = 0;
        float dx = c.x - d.x, dy = c.y - d.y, dd = sqrtf(dx * dx + dy * dy);
        if (dd > 9.f) { d.x += dx / dd * 9.f; d.y += dy / dd * 9.f; }
        dash--;
        if (dd <= 9.f + 3.5f || dash == 0) {          // contact (or time up): steal for sure
          d.x = clampf(c.x - 3.f, PX0 + 2, PX1 - 2); d.y = c.y;
          stealTo(0, dashI); dash = 0; ctrl = dashI;
        }
      }
    }
    // --- AI movement ---
    for (int t = 0; t < 2; t++) for (int i = 0; i < 3; i++) if (p[t][i].stun > 0) p[t][i].stun--;
    for (int t = 0; t < 2; t++) {
      Player &g = p[t][0];
      // pin the keeper 4px in front of the goal line (never stand on the line)
      g.x = g.tx = (t == 0) ? (float)(PX0 + GK_GAP) : (float)(PX1 - GK_GAP);
      // Simple Soccer "interpose": stay on the ball-goal-centre line, i.e. near the middle
      float ty = holdT >= 0 && holdT == t ? 64 : 64.f + (by - 64.f) * 0.35f;
      g.ty = clampf(ty, GY0 + 3, GY1 - 3);
      float gkspd = gkWalk(t);
      if (holdT < 0) {
        bool approaching = (t == 1) ? (bvx > 0.2f && bx < g.x + 2) : (bvx < -0.2f && bx > g.x - 2);
        if (approaching) {
          float dt = fabsf(bvx) > 0.05f ? (g.x - bx) / bvx : 0.f;
          if (dt < 0.f) dt = 0.f;
          g.ty = clampf(by + bvy * dt, GY0 + 3, GY1 - 3);
          gkspd = gkDive(t);
        }
      }
      if (gkReact[t] > 0) { gkReact[t]--; gkspd *= 0.35f; }
      float dy = g.ty - g.y; g.y += clampf(dy, -gkspd, gkspd);

      int chaser = -1;
      if (holdT < 0) {
        float d1 = dist(p[t][1].x, p[t][1].y, bx, by), d2 = dist(p[t][2].x, p[t][2].y, bx, by);
        chaser = d1 < d2 ? 1 : 2;
        if (recvT == t && recvI > 0) chaser = recvI;     // the intended receiver goes to meet the pass
      }
      for (int i = 1; i < 3; i++) {
        Player &q = p[t][i];
        if (q.stun > 0) {           // stagger: walk (slowly) back to the defensive spot
          defSpot(t, i, q.tx, q.ty);
          movePlayer(q, ((t == 1) ? bspd(0.30f) : 0.60f) * 0.30f);
          continue;
        }
        if (t == 0 && i == dashI && dash > 0) continue;   // dashing (power steal)
        if (t == 1 && roar > 0) {        // keeper roar: blue outfield retreat to their two corners
          q.tx = PX1 - 5; q.ty = (i == 1) ? PY0 + 4 : PY1 - 4; movePlayer(q, 2.2f); continue;
        }
        float wander = (t == 1) ? bspd(0.30f) : 0.60f;
        float carry  = (t == 1) ? bspd(0.42f) : 0.55f;
        float chase  = (t == 1) ? bspd(0.35f) : 0.70f;
        if (holdT == t && holdI == i && q.burst > 0) {   // burst away from the player it just beat
          q.burst--;
          q.tx = q.x + q.bdx * 20.f; q.ty = q.y + q.bdy * 20.f;
          movePlayer(q, (t == 1) ? bspd(0.9f) : 1.2f);
        } else if (holdT == t && holdI == i) {
          if (t == 1) {
            // dribble immediately toward the red goal, slip away from the nearest red
            float nd = 1e9f, nx = 0, ny = 0;
            for (int r = 0; r < 3; r++) {
              float d = dist(q.x, q.y, p[0][r].x, p[0][r].y);
              if (d < nd) { nd = d; nx = q.x - p[0][r].x; ny = q.y - p[0][r].y; }
            }
            float gy = q.y;
            if (nd < 16.f && nd > 0.1f) gy = clampf(q.y + (ny / nd) * 14.f, PY0 + 4, PY1 - 4);
            q.tx = PX0 + 12; q.ty = gy;
          } else {
            if (--q.retarget <= 0) {
              q.retarget = 15 + rnd() % 25;
              q.tx = clampf(q.x + (PX1 - 14 - q.x) * 0.35f + frnd(-10, 10), PX0 + 3, PX1 - 3);
              q.ty = clampf(q.y + frnd(-16, 16), PY0 + 3, PY1 - 3);
            }
          }
          movePlayer(q, carry);
        } else if (t == 1 && holdT == 1 && i != holdI) {
          // SupportAttacker: go to the best support spot
          bestSupportSpot(1, holdI, q.tx, q.ty);
          movePlayer(q, wander);
        } else if (t == 0 && holdT == 0 && i != holdI) {
          // red off-ball teammate: also use a support spot so play keeps flowing
          bestSupportSpot(0, holdI, q.tx, q.ty);
          movePlayer(q, wander);
        } else if (t == 0 && i == ctrl && userHold && holdT != 0) {
          if (holdT == 1) { q.tx = p[1][holdI].x; q.ty = p[1][holdI].y; } else { q.tx = bx; q.ty = by; }
          movePlayer(q, 0.9f);
        } else if (t == 1 && holdT == 0) {
          // only one blue presses, and only after reaction delay; the other wanders
          if (blueReact > 0) {
            defSpot(t, i, q.tx, q.ty); movePlayer(q, wander);   // switch to defending immediately
          } else {
            Player &c = p[0][holdI];
            int other = (i == 1) ? 2 : 1;
            bool presser = dist(q.x, q.y, c.x, c.y) <= dist(p[1][other].x, p[1][other].y, c.x, c.y) + (i < other ? 0.01f : 0);
            if (presser) { q.tx = c.x; q.ty = c.y; movePlayer(q, bspd(0.21f)); }
            else { defSpot(t, i, q.tx, q.ty); movePlayer(q, wander); }
          }
        } else if (t == 0 && holdT == 1) {          // red defends when blue has the ball
          defSpot(t, i, q.tx, q.ty); movePlayer(q, wander);
        } else if (i == chaser && recvT == t && recvI == i) {
          // ReceiveBall: run to the closest point on the ball's path (ahead of the ball)
          float vv = bvx * bvx + bvy * bvy;
          float u = vv > 1e-4f ? ((q.x - bx) * bvx + (q.y - by) * bvy) / vv : 0.f;
          if (u < 0.f) u = 0.f; if (u > 25.f) u = 25.f;
          q.tx = clampf(bx + bvx * u, PX0 + 2, PX1 - 2); q.ty = clampf(by + bvy * u, PY0 + 2, PY1 - 2);
          movePlayer(q, chase);
        } else if (i == chaser) {
          // ChaseBall
          q.tx = bx; q.ty = by; movePlayer(q, chase);
        } else {
          // ReturnToHomeRegion (formation slot, slightly biased by the ball)
          bool atk = (holdT == t) || (holdT < 0 && chaser != i);
          homeRegion(t, i, atk, q.tx, q.ty);
          movePlayer(q, wander);
        }
      }
    }
    // --- ball ---
    if (kickCool > 0) kickCool--;
    if (tackleGrace > 0) tackleGrace--;
    if (holdT >= 0) {
      syncBall();
      int o = 1 - holdT;
      // contact is against the CARRIER body only (not the ball's 3px attach offset)
      if (tackleGrace == 0 && holdI != 0) for (int i = 1; i < 3; i++) {
        if (p[o][i].stun > 0) continue;
        if (o == 1 && blueReact > 0) continue;   // blue still slow to react, but this does not block red
        float rc = (o == 1) ? 3.2f : 4.2f;
        if (dist(p[o][i].x, p[o][i].y, p[holdT][holdI].x, p[holdT][holdI].y) < rc) {
          stealTo(o, i);
          break;
        }
      }
      if (holdT == 1) {
        if (--aiTimer <= 0) {
          int wait = (int)(9.f / M + 0.5f); if (wait < 2) wait = 2;   // ~0.3s / M
          if (holdI == 0) { doPass(1); }                               // GK: release quickly
          else aiDecide(1, wait);
        }
      } else if (holdT == 0 && holdI == 0) {
        if (--aiTimer <= 0) { doPass(0); }                             // red GK auto-distributes
      }
    } else {
      float x0 = bx, y0 = by;
      trx[2] = trx[1]; try_[2] = try_[1]; trx[1] = trx[0]; try_[1] = try_[0]; trx[0] = bx; try_[0] = by;
      float nx = bx + bvx, ny = by + bvy; float fr = kickKind == 2 ? SHOT_FRICTION : 0.985f; bvx *= fr; bvy *= fr;
      // Swept movement in <=1px sub-steps: everything is tested in PATH ORDER, so a
      // fast ball can neither tunnel through a keeper sprite nor skip the goal line.
      // In each sub-step the goal (line crossing or net zone) is checked FIRST.
      int n = (int)ceilf(fmaxf(fabsf(nx - x0), fabsf(ny - y0))); if (n < 1) n = 1;
      float px = x0, py = y0;
      bool stopped = false;
      for (int k = 1; k <= n && !stopped; k++) {
        float cx = x0 + (nx - x0) * k / n, cy = y0 + (ny - y0) * k / n;
        if (shotIsGoal(px, py, cx, cy, true))  { bx = cx; by = cy; scored(0); return; }
        if (shotIsGoal(px, py, cx, cy, false)) { bx = cx; by = cy; scored(1); return; }
        // walls: the END LINE is x=PX1/PX0 itself. A ball only bounces if its path
        // crosses that line OUTSIDE the posts (inside the posts it was a goal above).
        if (cx > (float)PX1) { bx = (float)PX1 - 0.5f; by = cy; bvx = -fabsf(bvx) * 0.8f; stopped = true; break; }
        if (cx < (float)PX0) { bx = (float)PX0 + 0.5f; by = cy; bvx =  fabsf(bvx) * 0.8f; stopped = true; break; }
        if (cy < (float)PY0 + 1) { bx = cx; by = (float)PY0 + 1; bvy =  fabsf(bvy); stopped = true; break; }
        if (cy > (float)PY1 - 1) { bx = cx; by = (float)PY1 - 1; bvy = -fabsf(bvy); stopped = true; break; }
        px = cx; py = cy;
        if (ghost > 0) continue;
        if (collide(cx, cy)) { bx = cx; by = cy; return; }
      }
      if (!stopped) { bx = nx; by = ny; }
      if (ghost > 0) { if (--ghost == 0) { bvx *= 0.35f; bvy *= 0.35f; } }
    }
  }
  // ball at (cx,cy) touches a player? keeper = exact 3x3 sprite vs 2x2 ball.
  bool collide(float cx, float cy) {
    for (int t = 0; t < 2; t++) {
      Player &g = p[t][0];
      if (kickCool > 0 && kickT == t && kickI == 0) continue;
      if (t == 1 && cx >= (float)PX1) continue;
      if (t == 0 && cx <= (float)PX0) continue;
      if (spriteHit(g.x, g.y, SPR_PLAYER, cx, cy, SPR_BALL)) { collect(t, 0); return true; }
    }
    for (int t = 0; t < 2; t++) for (int i = 1; i < 3; i++) {
      if (kickCool > 0 && kickT == t && kickI == i) continue;
      if (dist(p[t][i].x, p[t][i].y, cx, cy) < 3.8f) { collect(t, i); return true; }
    }
    return false;
  }
  void collect(int t, int i) {
    if (kickT >= 0 && kickKind != 0) {
      if ((kickKind == 1 || kickKind == 3) && t == kickT) stPassOK[t]++;
      if (kickKind == 2 && t != kickT && i == 0) stSaves[t]++;
    }
    kickKind = 0; recvT = -1;
    holdT = t; holdI = i; tackleGrace = 20;
    if (i == 0) aiTimer = (t == 1) ? (int)(8.f / M + 0.5f) : 36;      // red GK: ~1.2s then auto pass
    else aiTimer = (t == 1) ? (int)(4.f / M + 0.5f) : (35 + rnd() % 40);
    bvx = bvy = 0;
    syncBall();
  }

  // Action selection from the models (HELIOS-style candidate evaluation)
  void aiDecide(int t, int wait) {
    float sx = p[t][holdI].x, sy = p[t][holdI].y;
    float shootV = xG(t, sx, sy);
    float pv; int m = bestPass(t, holdI, false, pv);
    float nd = markedBy(t, sx, sy);
    float keep = clampf((nd - 4.f) / 14.f, 0.15f, 1.f);              // dribble survives pressure?
    float ax = sx + (t == 0 ? 10.f : -10.f);
    float dribV = keep * (0.12f + spotValue(t, ax, sy)) * 0.92f;
    float thr = 0.22f * abil(t) * abil(t);   // weaker sides also take lower-quality shots
    if (shootV >= thr || (shootV >= 0.5f * thr && shootV >= pv && shootV >= dribV * 0.8f)) doShoot(t);
    else if (m >= 0 && ((pv > dribV && pv > 0.06f) || (nd < 9.f && pv > 0.03f))) passTo(t, m, 1);
    else aiTimer = wait;
  }
  void scored(int t) {
    sndMask |= SND_CHEER;
    score[t]++; goalTeam = t; goalTimer = GOAL_PAUSE; bvx = bvy = 0; ghost = 0; roar = 0; dash = 0;
    bx = clampf(bx, PX0 - GOAL_D + 1, PX1 + GOAL_D - 1);   // ball rests inside the net
    by = clampf(by, GY0 + 1, GY1 - 1);
  }

  // ---------------- rendering ----------------
  static void box(int x, int y, int w, int h, uint16_t c) { px_fill(x, y, w, h, c); }
  static void rectO(int x0, int y0, int x1, int y1, uint16_t c) {
    box(x0, y0, x1 - x0 + 1, 1, c); box(x0, y1, x1 - x0 + 1, 1, c);
    box(x0, y0, 1, y1 - y0 + 1, c); box(x1, y0, 1, y1 - y0 + 1, c);
  }
  static void circleO(int cx, int cy, int r, uint16_t c) {
    int x = r, y = 0, e = 1 - r;
    while (x >= y) {
      box(cx + x, cy + y, 1, 1, c); box(cx - x, cy + y, 1, 1, c); box(cx + x, cy - y, 1, 1, c); box(cx - x, cy - y, 1, 1, c);
      box(cx + y, cy + x, 1, 1, c); box(cx - y, cy + x, 1, 1, c); box(cx + y, cy - x, 1, 1, c); box(cx - y, cy - x, 1, 1, c);
      y++; if (e < 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; }
    }
  }
  static const uint8_t *glyph(char ch) {
    // 3x5 pixel font: digits, A-Z, a few symbols
    static const uint8_t D[10][5] = {{7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},{7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7}};
    static const uint8_t L[26][5] = {
      {2,5,7,5,5},{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},{7,4,6,4,4},{7,4,5,5,7},{5,5,7,5,5},{7,2,2,2,7},
      {1,1,1,5,2},{5,5,6,5,5},{4,4,4,4,7},{5,7,7,5,5},{6,5,5,5,5},{7,5,5,5,7},{6,5,6,4,4},{2,5,5,6,3},{6,5,6,5,5},
      {3,4,2,1,6},{7,2,2,2,2},{5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},{7,1,2,4,7}};
    static const uint8_t S_COLON[5] = {0,2,0,2,0}, S_EXCL[5] = {2,2,2,0,2}, S_GT[5] = {4,2,1,2,4},
                         S_DOT[5] = {0,0,0,0,2}, S_SP[5] = {0,0,0,0,0}, S_DASH[5] = {0,0,7,0,0}, S_X[5] = {5,5,2,5,5};
    if (ch >= '0' && ch <= '9') return D[ch - '0'];
    if (ch >= 'A' && ch <= 'Z') return L[ch - 'A'];
    switch (ch) { case ':': return S_COLON; case '!': return S_EXCL; case '>': return S_GT; case '.': return S_DOT;
                  case '-': return S_DASH; case '*': return S_X; default: return S_SP; }
  }
  static void drawCh(int x, int y, char ch, int s, uint16_t c) {
    const uint8_t *g = glyph(ch);
    for (int r = 0; r < 5; r++) for (int k = 0; k < 3; k++) if (g[r] & (4 >> k)) box(x + k * s, y + r * s, s, s, c);
  }
  static void drawStr(int x, int y, const char *str, int s, uint16_t c) {
    for (; *str; str++) { drawCh(x, y, *str, s, c); x += 4 * s; }
  }
  static int strW(const char *str, int s) { int n = 0; while (str[n]) n++; return n * 4 * s - s; }
  static void drawCenter(int y, const char *str, int s, uint16_t c) { drawStr(64 - strW(str, s) / 2, y, str, s, c); }
  void dot(float fx, float fy, int w, uint16_t c) { box((int)(fx + 0.5f) - w / 2, (int)(fy + 0.5f) - w / 2, w, w, c); }

  void drawClock() {
    int tot = matchLeft / 30;
    char buf[5] = { (char)('0' + tot / 60), ':', (char)('0' + (tot % 60) / 10), (char)('0' + (tot % 60) % 10), 0 };
    drawStr(48, 108, buf, 2, COL_WHITE);
  }

  static const char *diffName(int d) { return d == 0 ? "ROOKIE" : (d == 1 ? "PRO" : "LEGEND"); }
  static const char *skillName(int k) { return k == 0 ? "POWER SHOT" : (k == 1 ? "POWER STEAL" : "KEEPER ROAR"); }
  static const char *skillCond(int k) { return k == 1 ? "WHEN BLUE HAS BALL" : "WHEN RED HAS BALL"; }

  // 26x26 skill icon box
  static void drawIcon(int k, int x, int y, bool sel) {
    uint16_t bg = C565(24, 60, 24), bd = sel ? COL_YELLOW : C565(90, 90, 90);
    box(x, y, 26, 26, bg); rectO(x, y, x + 25, y + 25, bd); if (sel) rectO(x + 1, y + 1, x + 24, y + 24, bd);
    if (k == 0) {                                   // power shot: ball with speed streaks
      box(x + 4, y + 8, 10, 1, COL_YELLOW); box(x + 2, y + 12, 12, 1, COL_YELLOW); box(x + 5, y + 16, 9, 1, COL_YELLOW);
      box(x + 16, y + 10, 5, 5, COL_WHITE); box(x + 15, y + 11, 7, 3, COL_WHITE);
    } else if (k == 1) {                            // power steal: red dashes >> to blue holding ball
      box(x + 3, y + 11, 4, 4, COL_RED);
      box(x + 9, y + 9, 1, 1, COL_YELLOW); box(x + 10, y + 10, 1, 1, COL_YELLOW); box(x + 11, y + 11, 1, 1, COL_YELLOW);
      box(x + 10, y + 12, 1, 1, COL_YELLOW); box(x + 9, y + 13, 1, 1, COL_YELLOW);
      box(x + 13, y + 9, 1, 1, COL_YELLOW); box(x + 14, y + 10, 1, 1, COL_YELLOW); box(x + 15, y + 11, 1, 1, COL_YELLOW);
      box(x + 14, y + 12, 1, 1, COL_YELLOW); box(x + 13, y + 13, 1, 1, COL_YELLOW);
      box(x + 19, y + 11, 4, 4, COL_BLUE); box(x + 18, y + 13, 2, 2, COL_WHITE);
    } else {                                        // keeper roar: blue players pushed into the corners
      rectO(x + 3, y + 5, x + 22, y + 20, COL_WHITE);
      box(x + 19, y + 6, 3, 3, COL_BLUE); box(x + 19, y + 17, 3, 3, COL_BLUE);
      box(x + 6, y + 11, 3, 3, COL_RED);
      box(x + 13, y + 8, 1, 7, COL_YELLOW); box(x + 13, y + 17, 1, 1, COL_YELLOW);
    }
  }

  void renderMenu() {
    uint16_t gray = C565(140, 140, 140);
    if (phase == 0) {
      drawCenter(12, "LEVEL", 2, COL_YELLOW);
      for (int d = 0; d < 3; d++) {
        int y = 34 + d * 22; bool sel = (d == menuSel);
        uint16_t c = sel ? COL_YELLOW : gray;
        drawCenter(y, diffName(d), 2, c);
        if (sel) drawStr(64 - strW(diffName(d), 2) / 2 - 10, y, ">", 2, COL_YELLOW);
        for (int k = 0; k <= d; k++) box(64 + strW(diffName(d), 2) / 2 + 5 + k * 4, y + 3, 3, 3, sel ? COL_RED : C565(110, 50, 50));
      }
      const char *m = menuSel == 0 ? "AI X1.2" : (menuSel == 1 ? "AI X1.44" : "AI X1.73");
      drawCenter(100, m, 1, COL_WHITE);
      drawCenter(110, "CLICK NEXT HOLD OK", 1, gray);
    } else {
      drawCenter(12, "SKILL", 2, COL_YELLOW);
      for (int k = 0; k < 3; k++) drawIcon(k, 17 + k * 34, 30, k == menuSel);
      drawCenter(62, skillName(menuSel), 2, COL_WHITE);
      drawCenter(79, skillCond(menuSel), 1, menuSel == 1 ? COL_BLUE : COL_RED);
      if (audioOK) {
        int bw = 64, bx0 = 32, by0 = 90;
        rectO(bx0 - 1, by0 - 1, bx0 + bw, by0 + 5, gray);
        int fw = (int)(clampf(micLevel, 0.f, 1.f) * bw);
        uint16_t bc = micLevel > 0.66f ? COL_RED : (micLevel > 0.4f ? COL_YELLOW : C565(60, 200, 60));
        if (fw > 0) box(bx0, by0, fw, 5, bc);
        box(bx0 + (bw * 2) / 3, by0 - 2, 1, 9, COL_WHITE);       // trigger marker
        if (blowFlash > 0) drawCenter(97, "BLOW!", 1, COL_YELLOW);
        else drawCenter(97, "BLOW TO TEST", 1, gray);
      } else {
        drawCenter(92, "NO MIC - SKILLS OFF", 1, COL_RED);
      }
      drawCenter(108, "CLICK NEXT HOLD OK", 1, gray);
    }
  }

  void render() {
    box(0, 0, 128, 128, COL_BLACK);
    if (phase != 2) { renderMenu(); return; }
    if (over) {
      drawStr(28, 42, "FULL TIME", 2, COL_YELLOW);
      drawCh(40, 68, '0' + (score[0] % 10), 3, COL_RED);
      drawCh(58, 68, ':', 3, COL_WHITE);
      drawCh(76, 68, '0' + (score[1] % 10), 3, COL_BLUE);
      drawCenter(96, "PRESS KEY", 1, C565(140, 140, 140));
      return;
    }
    for (int x = PX0, k = 0; x <= PX1; x += 8, k++) {
      int w = (x + 8 > PX1 + 1) ? PX1 + 1 - x : 8;
      box(x, PY0, w, PY1 - PY0 + 1, (k & 1) ? COL_GRASS2 : COL_GRASS1);
    }
    rectO(PX0, PY0, PX1, PY1, COL_WHITE);
    box(64, PY0, 1, PY1 - PY0 + 1, COL_WHITE);
    circleO(64, 64, 9, COL_WHITE); box(63, 63, 3, 3, COL_WHITE);
    rectO(PX0, 42, PX0 + 11, 86, COL_WHITE); rectO(PX1 - 11, 42, PX1, 86, COL_WHITE);
    box(PX0 - GOAL_D, GY0, GOAL_D, GY1 - GY0 + 1, debugGoal ? COL_YELLOW : COL_NET);
    box(PX1 + 1, GY0, GOAL_D, GY1 - GY0 + 1, debugGoal ? COL_YELLOW : COL_NET);
    rectO(PX0 - GOAL_D, GY0, PX0 - 1, GY1, COL_WHITE);
    rectO(PX1 + 1, GY0, PX1 + GOAL_D, GY1, COL_WHITE);
    if (debugGoal) {
      box(PX0, GY0, 1, GY1 - GY0 + 1, COL_YELLOW);
      box(PX1, GY0, 1, GY1 - GY0 + 1, COL_YELLOW);
    }
    char a = '0' + (score[0] % 10), b = '0' + (score[1] % 10);
    drawCh(46, 11, a, 2, COL_RED); drawCh(61, 11, ':', 2, COL_WHITE); drawCh(76, 11, b, 2, COL_BLUE);
    // skill charges: 3 small dots under the score
    for (int k = 0; k < 3; k++) box(57 + k * 5, 24, 3, 3, k < charges ? COL_YELLOW : C565(70, 70, 70));
    drawClock();
    for (int t = 0; t < 2; t++) for (int i = 0; i < 3; i++) {
      dot(p[t][i].x, p[t][i].y, 3, t == 0 ? COL_RED : COL_BLUE);
    }
    box((int)(p[0][ctrl].x + 0.5f), (int)(p[0][ctrl].y + 0.5f) - 4, 1, 1, COL_WHITE);
    if (ghost > 0) for (int k = 2; k >= 0; k--) dot(trx[k], try_[k], 2, C565(200 - k * 45, 200 - k * 45, 120));
    dot(bx, by, 2, COL_WHITE);
    if (lvlLabel > 0) {
      const char *n = diffName(diff);
      drawCenter(35, n, 1, COL_BLACK); drawCenter(34, n, 1, COL_WHITE);
    }
    if (skillFlash > 0) {
      const char *t = flashKind == 1 ? "POWER!" : (flashKind == 2 ? "STEAL!" : (flashKind == 3 ? "ROAR!" : (flashKind == 4 ? "MISS *" : "NO SKILL")));
      uint16_t c = (flashKind == 4 || flashKind == 5) ? COL_RED : (((skillFlash / 4) & 1) ? COL_YELLOW : COL_WHITE);
      int w = strW(t, 2) + 10;
      box(64 - w / 2, 31, w, 16, COL_BLACK); rectO(64 - w / 2, 31, 64 + w / 2 - 1, 46, c);
      drawCenter(36, t, 2, c);
    }
    if (goalTimer > 0) {
      uint16_t c = (goalTimer / 5) & 1 ? COL_YELLOW : COL_WHITE;
      box(30, 52, 68, 24, COL_BLACK);
      rectO(30, 52, 97, 75, goalTeam == 0 ? COL_RED : COL_BLUE);
      drawStr(36, 56, "GOAL!", 3, c);
    }
    if (exitFlash > 0) {
      uint16_t c = ((exitFlash / 4) & 1) ? COL_YELLOW : COL_WHITE;
      box(34, 52, 60, 24, COL_BLACK); rectO(34, 52, 93, 75, c);
      drawStr(42, 56, "EXIT", 3, c);
    }
  }
};
