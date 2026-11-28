// Synthesised sound effects (portable; no flash samples). 16 kHz mono, int16.
//   SND_WHISTLE  : one pea-whistle blast (kickoff / restart after a goal)
//   SND_FULLTIME : three whistles, the last one long
//   SND_CHEER    : crowd cheer, a filtered-noise swell with crackle
// The platform pulls samples with Synth::fill(); everything is generated on the fly.
#pragma once
#include <stdint.h>
#include <math.h>

enum { SND_WHISTLE = 1, SND_FULLTIME = 2, SND_CHEER = 4 };
#define SND_RATE 16000
#define SND_PEAK 9000          // sample peak (of 32767): moderate volume, see README

struct Synth {
  int kind = 0;                // 0 = idle
  int pos = 0, total = 0;
  float ph = 0, vph = 0, tph = 0;     // whistle phases
  float lp1 = 0, lp2 = 0, hp = 0, crk = 1.f;
  uint32_t r = 0x1234567u;
  float rnd() { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (r & 0xFFFFFF) / 8388608.f - 1.f; }

  static int lengthMs(int k) { return k == SND_WHISTLE ? 480 : (k == SND_FULLTIME ? 1900 : 2600); }
  void start(int k) {
    kind = k; pos = 0; total = (int)((long)lengthMs(k) * SND_RATE / 1000);
    ph = vph = tph = lp1 = lp2 = hp = 0; crk = 1.f;
  }
  bool busy() const { return kind != 0; }

  // one pea whistle sample; t = time inside the blast, d = blast length (s)
  float whistle(float t, float d) {
    float env = 1.f;
    float a = 0.03f, rel = 0.06f;
    if (t < a) env = t / a; else if (t > d - rel) env = (d - t) / rel;
    if (env < 0) env = 0;
    vph += 2.f * 3.14159265f * 6.5f / SND_RATE;                 // slow vibrato
    float f = 2850.f + 90.f * sinf(vph) + 25.f * (1.f - env);   // slight pitch settle
    ph += 2.f * 3.14159265f * f / SND_RATE;
    tph += 2.f * 3.14159265f * 36.f / SND_RATE;                  // the pea: fast amplitude trill
    float trill = 0.72f + 0.28f * sinf(tph);
    float s = sinf(ph) * 0.8f + sinf(2.f * ph) * 0.12f + rnd() * 0.06f;   // pure tone + breath
    return s * trill * env;
  }
  float cheer(float t, float d) {
    float x = rnd();
    lp1 += 0.30f * (x - lp1);                 // ~ 1.1 kHz low-pass
    lp2 += 0.05f * (lp1 - lp2);               // ~ 130 Hz
    float band = lp1 - lp2;                   // crude band-pass 130 Hz .. 1.1 kHz
    hp += 0.8f * (x - hp);                    // a little air on top
    float s = band * 3.2f + (x - hp) * 0.25f;
    // swell: 0.5 s rise, hold, 1.2 s fade; slow "wave" modulation and crackle like applause
    float env = t < 0.5f ? t / 0.5f : (t > d - 1.2f ? (d - t) / 1.2f : 1.f);
    if (env < 0) env = 0;
    env = env * env * (3.f - 2.f * env);
    float wave = 0.80f + 0.20f * sinf(2.f * 3.14159265f * 3.1f * t) * sinf(2.f * 3.14159265f * 1.3f * t + 1.f);
    if ((r & 0x3F) == 0) crk = 0.55f + 0.9f * (float)((r >> 8) & 0xFF) / 255.f;   // random crackle level
    crk += (1.f - crk) * 0.002f;
    return s * env * wave * crk * 0.42f;
  }
  // fills up to n mono samples; returns how many were written (0 when finished)
  int fill(int16_t *out, int n) {
    if (!kind) return 0;
    int i = 0;
    for (; i < n && pos < total; i++, pos++) {
      float t = (float)pos / SND_RATE, v = 0.f;
      if (kind == SND_WHISTLE) v = whistle(t, lengthMs(kind) / 1000.f);
      else if (kind == SND_FULLTIME) {
        // blasts: 0-0.35, 0.50-0.85, 1.00-1.90 s
        if (t < 0.35f) v = whistle(t, 0.35f);
        else if (t >= 0.50f && t < 0.85f) v = whistle(t - 0.50f, 0.35f);
        else if (t >= 1.00f) v = whistle(t - 1.00f, 0.90f);
      } else v = cheer(t, lengthMs(kind) / 1000.f);
      v *= (float)SND_PEAK;
      out[i] = (int16_t)(v > 32000.f ? 32000.f : (v < -32000.f ? -32000.f : v));
    }
    if (pos >= total) kind = 0;
    return i;
  }
};
