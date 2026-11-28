// Button state machine (portable, host-testable). GPIO0, active low.
// 25 ms debounce. Hold 500 ms = long press (fires while held, no click on release).
// Attack (red holds the ball, not during a goal pause):
//   1 click  -> pass to teammate        (event 1, after a 300 ms window)
//   2 clicks -> back pass to our keeper (event 3, after a further 300 ms window)
//   3 clicks -> exit to the level menu  (event 4, on the third release)
//   hold     -> shoot                   (event 2)
// Defense / loose ball / goal pause: each click fires immediately (event 1 = switch);
//   if 3 clicks land with gaps under 300 ms, the third one is event 4 (exit) instead.
//   Earlier switches already happened; that is intentional. Menus are unchanged (no exit).
#pragma once
#include "game.h"

struct BtnFSM {
  static const uint32_t DEBOUNCE_MS = 25, LONG_MS = 500, DOUBLE_MS = 300;
  bool stable = false, raw = false, waitRelease = true, holding = false;
  int burst = 0;                 // short clicks counted in the current burst
  uint32_t rawSince = 0, pressStart = 0, burstAt = 0;

  static bool inMatch(const Game &g) { return g.phase == 2 && !g.over && g.exitFlash == 0; }
  static bool isAttack(const Game &g) { return inMatch(g) && g.holdT == 0 && g.goalTimer == 0; }

  // returns 0 none, 1 click, 2 long press, 3 double click (back pass), 4 triple click (exit)
  int feed(bool r, uint32_t now, Game &g) {
    if (r != raw) { raw = r; rawSince = now; }
    if (waitRelease && !raw && !stable && now - rawSince >= DEBOUNCE_MS) waitRelease = false;  // boot: key is up
    if (now - rawSince >= DEBOUNCE_MS && stable != raw) {
      stable = raw;
      if (waitRelease) { if (!stable) waitRelease = false; return 0; }
      if (g.phase == 2 && g.over) {
        if (stable) { g.toMenu(); waitRelease = true; burst = 0; }
        return 0;
      }
      if (g.exitFlash > 0) return 0;                 // EXIT banner: ignore further presses
      if (stable) { pressStart = now; holding = false; return 0; }
      if (holding) { holding = false; g.userHold = false; burst = 0; return 0; }
      if (g.phase != 2) { burst = 0; return 1; }     // menus: fire immediately, never exit
      bool attack = isAttack(g);
      if (attack) {
        if (burst >= 1 && now - burstAt < DOUBLE_MS) {
          burst++; burstAt = now;
          if (burst >= 3) { burst = 0; return 4; }   // third click: exit, not a back pass
          return 0;                                  // second click: wait for a possible third
        }
        burst = 1; burstAt = now; return 0;          // first click: wait
      }
      // defense, loose ball, or goal pause: switch immediately, watch for a 3-click exit
      if (burst >= 1 && now - burstAt < DOUBLE_MS) {
        burst++; burstAt = now;
        if (burst >= 3) { burst = 0; return 4; }
        return 1;
      }
      burst = 1; burstAt = now; return 1;
    }
    if (burst > 0 && !stable && now - burstAt >= DOUBLE_MS) {
      int n = burst; burst = 0;
      if (isAttack(g)) {
        if (n == 1) return 1;                        // single click: pass
        if (n == 2) return 3;                        // double click: back pass
      }
      return 0;                                      // defense burst expired (switches already fired)
    }
    if (!waitRelease && stable && !holding && !(g.phase == 2 && g.over) && g.exitFlash == 0
        && now - pressStart >= LONG_MS) {
      holding = true; burst = 0;
      if (g.phase != 2) return 2;                    // menu: confirm
      if (g.holdT == 0 && g.goalTimer == 0) return 2; // attack: shoot once
      g.userHold = true;                             // defense / loose: chase while held
    }
    return 0;
  }
};
