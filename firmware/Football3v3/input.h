// Button state machine (portable, host-testable). GPIO0, active low.
// 25 ms debounce. Hold 500 ms = long press (fires while held, no click on release).
// Attack (red holds the ball): a single click waits 300 ms for a second click.
//   1 click  -> pass to teammate        (event 1, after the 300 ms window)
//   2 clicks -> back pass to our keeper (event 3)
//   hold     -> shoot                   (event 2)
// Defense / loose ball / menus: clicks fire immediately (no window); hold = chase / confirm.
#pragma once
#include "game.h"

struct BtnFSM {
  static const uint32_t DEBOUNCE_MS = 25, LONG_MS = 500, DOUBLE_MS = 300;
  bool stable = false, raw = false, waitRelease = true, holding = false, pending = false;
  uint32_t rawSince = 0, pressStart = 0, pendAt = 0;
  // returns 0 none, 1 click, 2 long press, 3 double click (attack back pass)
  int feed(bool r, uint32_t now, Game &g) {
    if (r != raw) { raw = r; rawSince = now; }
    if (waitRelease && !raw && !stable && now - rawSince >= DEBOUNCE_MS) waitRelease = false;  // boot: key is up
    if (now - rawSince >= DEBOUNCE_MS && stable != raw) {
      stable = raw;
      if (waitRelease) { if (!stable) waitRelease = false; return 0; }
      if (g.phase == 2 && g.over) {
        if (stable) { g.toMenu(); waitRelease = true; pending = false; }
        return 0;
      }
      if (stable) { pressStart = now; holding = false; return 0; }
      if (holding) { holding = false; g.userHold = false; return 0; }
      bool attack = g.phase == 2 && g.holdT == 0 && g.goalTimer == 0;
      if (pending) { pending = false; return attack ? 3 : 1; }
      if (attack) { pending = true; pendAt = now; return 0; }
      return 1;
    }
    if (pending && !stable && now - pendAt >= DOUBLE_MS) {
      pending = false;
      return (g.phase == 2 && g.holdT == 0) ? 1 : 0;   // possession lost meanwhile: drop it
    }
    if (!waitRelease && stable && !holding && !(g.phase == 2 && g.over) && now - pressStart >= LONG_MS) {
      holding = true; pending = false;
      if (g.phase != 2) return 2;          // menu: confirm
      if (g.holdT == 0) return 2;          // attack: shoot once
      g.userHold = true;                   // defense / loose: chase while held
    }
    return 0;
  }
};
