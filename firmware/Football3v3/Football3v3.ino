// 3v3 pixel football for StackAnyWay AI ring (ESP32-S3, 128x128 GC9A01 round LCD)
// Menus: level select -> skill select (click = next, hold 0.5 s = OK).
// Attack (red has ball): click=pass, hold 0.5s=shoot.  Defense / loose ball: click=switch, hold=chase.
// Skills are fired by BLOWING into the microphone (ES8311 codec).
#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <ESP_I2S.h>
#include "game.h"
#include "input.h"

// ======================= TUNABLE: blow detection =======================
#define MIC_RATE            16000   // Hz
#define BLOW_WIN_MS         20      // RMS window
#define BLOW_K              3.0f    // RMS must exceed noise floor * K ...
#define BLOW_ABS_MIN        400.0f  // ... and this absolute RMS (int16 units). Measured: ambient 12-40, real blows 3000-6000, click tails 100-250
#define BLOW_FLOOR_MAX      50.0f   // noise floor never climbs above this
#define BLOW_LF_RATIO       0.30f   // share of energy below ~300 Hz, smoothed ~100 ms. Measured real blows: 0.40-0.58 (old gate 0.55 rejected most)
#define BLOW_LOUD_RMS       1200.0f // very loud sustained sound counts as a blow whatever its spectrum
#define BLOW_HOLD_MS        160     // must stay loud this long (net: rises 20 ms/window, falls 10 ms/window)
#define BLOW_LOUD_HOLD_MS   160     // hold needed for the BLOW_LOUD_RMS route
#define BLOW_COOLDOWN_MS    1200
#define BLOW_MUTE_BTN_MS    350     // ignore mic right after / during a button press (click noise)
#define MIC_PGA_REG14       0x1A    // ES8311 reg 0x14: analog mic + PGA gain (0x1A = +30 dB)
#define MIC_ADC_SCALE_REG16 0x24    // ES8311 reg 0x16: ADC gain scale
#define MIC_DEBUG_PRINT     1       // print RMS to serial 4x per second
// ========================================================================

#define LCD_RST 38
#define LCD_MOSI 39
#define LCD_SCLK 40
#define LCD_CS 41
#define LCD_DC 42
#define LCD_BL 14
#define PA_EN 3          // speaker amp enable: keep LOW
#define KEY_PIN 0
// audio (from schematic a17.pdf): ES8311 I2C on GP11 (SDA) / GP10 (SCL); I2S MCLK=GP8 BCLK=GP4 LRCK=GP6 ADC data out=GP5 DAC in=GP7
#define I2C_SDA 11
#define I2C_SCL 10
#define I2S_MCLK 8
#define I2S_BCLK 4
#define I2S_LRCK 6
#define I2S_DIN  5       // ES8311 ASDOUT -> ESP (mic)
#define I2S_DOUT 7       // ESP -> ES8311 DSDIN (unused)
#define ES8311_ADDR_A 0x18
#define ES8311_ADDR_B 0x19

Arduino_DataBus *bus = new Arduino_ESP32SPI(LCD_DC, LCD_CS, LCD_SCLK, LCD_MOSI, GFX_NOT_DEFINED);
Arduino_GFX *panel = new Arduino_GC9A01(bus, LCD_RST, 0, true, 128, 128, 2, 1, 2, 1);
Arduino_Canvas *cv = new Arduino_Canvas(128, 128, panel, 0, 0);
Game game;
I2SClass i2s;

void px_fill(int x, int y, int w, int h, uint16_t c) { cv->fillRect(x, y, w, h, c); }

static void cmdBytes(uint8_t cmd, const uint8_t *d, int n) {
  bus->beginWrite();
  bus->writeCommand(cmd);
  for (int i = 0; i < n; i++) bus->write(d[i]);
  bus->endWrite();
}
static void panelExtraInit() {
  static const uint8_t c62[] = {0x18,0x0D,0x71,0xED,0x70,0x70,0x18,0x0F,0x71,0xEF,0x70,0x70};
  static const uint8_t c63[] = {0x18,0x11,0x71,0xF1,0x70,0x70,0x18,0x13,0x71,0xF3,0x70,0x70};
  static const uint8_t cC3[] = {0x1F}, cC4[] = {0x1F}, c36[] = {0x08};
  static const uint8_t cE0[] = {0xF0,0x05,0x0A,0x0B,0x07,0x2B,0x34,0x4C,0x4A,0x18,0x14,0x13,0x2C,0x32,0x0F};
  static const uint8_t cE1[] = {0xF0,0x07,0x0C,0x0D,0x09,0x28,0x33,0x4C,0x4A,0x18,0x14,0x13,0x2C,0x32,0x0F};
  cmdBytes(0xFE, nullptr, 0); cmdBytes(0xEF, nullptr, 0);
  cmdBytes(0x62, c62, sizeof c62); cmdBytes(0x63, c63, sizeof c63);
  cmdBytes(0xC3, cC3, 1); cmdBytes(0xC4, cC4, 1);
  cmdBytes(0xE0, cE0, sizeof cE0); cmdBytes(0xE1, cE1, sizeof cE1);
  cmdBytes(0x36, c36, 1);
}

// ============================ audio / blow ============================
static volatile bool g_btnDown = false;
static volatile uint32_t g_btnChangeMs = 0;
static volatile bool g_blow = false;
static volatile float g_level = 0.f;     // 0..1 for UI bar (1.0 = 1.5x trigger threshold)
static volatile float g_rms = 0.f, g_floor = 0.f, g_ratio = 0.f;
static volatile bool g_audioOK = false;
static uint8_t es_addr = 0;

static bool esWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(es_addr); Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}
static int esRead(uint8_t reg) {
  Wire.beginTransmission(es_addr); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom((int)es_addr, 1) != 1) return -1;
  return Wire.read();
}
static bool es8311Init() {
  Wire.begin(I2C_SDA, I2C_SCL, 100000);
  const uint8_t addrs[2] = {ES8311_ADDR_A, ES8311_ADDR_B};
  for (int k = 0; k < 2 && !es_addr; k++) {
    Wire.beginTransmission(addrs[k]);
    if (Wire.endTransmission() == 0) es_addr = addrs[k];
  }
  if (!es_addr) { Serial.println("ES8311: no I2C ACK at 0x18/0x19"); return false; }
  int id1 = esRead(0xFD), id2 = esRead(0xFE), ver = esRead(0xFF);
  Serial.printf("ES8311 @0x%02X chip id %02X %02X ver %02X (expect 83 11)\n", es_addr, id1, id2, ver);
  if (id1 != 0x83) return false;
  // reset + base config (follows Espressif es8311 driver: slave mode, MCLK=256*Fs, 16 kHz, I2S 16 bit)
  esWrite(0x00, 0x1F); delay(20); esWrite(0x00, 0x00); esWrite(0x00, 0x80);
  esWrite(0x01, 0x3F);                 // all clocks on, MCLK from pin
  esWrite(0x02, 0x00);                 // pre_div=1, pre_multi=x1
  esWrite(0x03, 0x10);                 // adc osr
  esWrite(0x04, 0x20);                 // dac osr
  esWrite(0x05, 0x00);                 // adc/dac div = 1
  esWrite(0x06, 0x03);                 // bclk div = 4
  esWrite(0x07, 0x00); esWrite(0x08, 0xFF);   // LRCK = MCLK/256
  esWrite(0x09, 0x0C); esWrite(0x0A, 0x0C);   // I2S, 16 bit, unmuted
  esWrite(0x0D, 0x01);                 // power up analog
  esWrite(0x0E, 0x02);                 // enable PGA + ADC modulator
  esWrite(0x12, 0x00);                 // power up DAC (unused)
  esWrite(0x13, 0x10);
  esWrite(0x1B, 0x0A); esWrite(0x1C, 0x6A);   // ADC HPF
  esWrite(0x14, MIC_PGA_REG14);        // analog mic, PGA gain
  esWrite(0x16, MIC_ADC_SCALE_REG16);  // ADC scale
  esWrite(0x17, 0xBF);                 // ADC volume 0 dB
  esWrite(0x32, 0x00);                 // DAC volume muted
  return true;
}

static void micTask(void *) {
  static int16_t buf[(MIC_RATE / 1000) * BLOW_WIN_MS * 2];      // stereo frames
  const int frames = (MIC_RATE / 1000) * BLOW_WIN_MS;
  float dc = 0, lp = 0, floorV = -1;
  const float aLP = 0.111f;                                      // ~300 Hz one-pole @16k
  bool armed = true; uint32_t quiet = 0;
  uint32_t hold = 0, holdLoud = 0, cooldownUntil = 0, lastPrint = 0, zeroMs = 0, okMs = 0;
  float lvl = 0, smT = 0, smL = 0;                               // smoothed total / low-band energy (~100 ms)
  for (;;) {
    size_t n = i2s.readBytes((char *)buf, sizeof(buf));
    if (n < sizeof(buf)) { vTaskDelay(1); continue; }
    uint32_t now = millis();
    double eT = 0, eL = 0; bool anyNZ = false; int pk = 0;
    for (int i = 0; i < frames; i++) {
      int16_t raw16 = buf[i * 2];                  // left slot = mic
      float x = (float)raw16;
      if (raw16 != 0) anyNZ = true;
      int a = raw16 < 0 ? -raw16 : raw16; if (a > pk) pk = a;
      dc += (x - dc) * 0.002f; x -= dc;
      lp += aLP * (x - lp);
      eT += x * x; eL += lp * lp;
    }
    float rms = sqrtf((float)(eT / frames));
    smT += ((float)eT - smT) * 0.3f; smL += ((float)eL - smL) * 0.3f;
    float ratio = smT > 1.f ? smL / smT : 0.f;
    if (ratio > 1.f) ratio = 1.f;
    if (!anyNZ) { zeroMs += BLOW_WIN_MS; if (zeroMs > 3000 && g_audioOK) { g_audioOK = false; Serial.println("MIC: all-zero samples for 3 s -> skills disabled"); } }
    else { zeroMs = 0; okMs += BLOW_WIN_MS; if (okMs > 500 && !g_audioOK && zeroMs == 0) g_audioOK = true; }
    if (floorV < 0) floorV = (rms < 5 ? 5 : (rms > BLOW_FLOOR_MAX ? BLOW_FLOOR_MAX : rms));
    float thr = floorV * BLOW_K; if (thr < BLOW_ABS_MIN) thr = BLOW_ABS_MIN;
    bool muted = g_btnDown || (now - g_btnChangeMs) < BLOW_MUTE_BTN_MS;
    // a clipped / saturated signal is almost certainly a direct blow: relax the spectral test
    bool clipped = pk >= 30000;
    bool loud = !muted && rms > thr;
    bool cand = loud && (ratio >= BLOW_LF_RATIO || clipped);
    bool candLoud = !muted && rms > BLOW_LOUD_RMS;
    // after a trigger, wait until the blow's long decay tail has died away before arming again (prevents double fire)
    if (!armed) { if (rms < thr * 0.7f) quiet += BLOW_WIN_MS; else quiet = 0; if (quiet >= 60) { armed = true; quiet = 0; } cand = candLoud = false; hold = holdLoud = 0; }
    if (cand) hold += BLOW_WIN_MS; else hold = hold > 10 ? hold - 10 : 0;
    if (candLoud) holdLoud += BLOW_WIN_MS; else holdLoud = holdLoud > 10 ? holdLoud - 10 : 0;
    // noise floor follows only quiet windows (never the blow itself) and is capped
    if (!muted && rms < floorV * 2.0f + 5.f) { floorV += (rms - floorV) * 0.02f; if (floorV < 5) floorV = 5; if (floorV > BLOW_FLOOR_MAX) floorV = BLOW_FLOOR_MAX; }
    if ((hold >= BLOW_HOLD_MS || holdLoud >= BLOW_LOUD_HOLD_MS) && now > cooldownUntil) {
      g_blow = true; cooldownUntil = now + BLOW_COOLDOWN_MS; hold = 0; holdLoud = 0; armed = false; quiet = 0;
      Serial.printf("BLOW! rms=%.0f lf=%.2f pk=%d thr=%.0f\n", rms, ratio, pk, thr);
    }
    float target = muted ? 0.f : (rms / thr) / 1.5f; if (target > 1.f) target = 1.f;
    lvl += (target - lvl) * 0.5f;
    g_level = lvl; g_rms = rms; g_floor = floorV; g_ratio = ratio;
#if MIC_DEBUG_PRINT
    if (now - lastPrint >= 250) { lastPrint = now; Serial.printf("MIC rms=%.0f pk=%d floor=%.0f thr=%.0f lf=%.2f hold=%u%s\n", rms, pk, floorV, thr, ratio, (unsigned)hold, muted ? " (muted)" : ""); }
    else if (rms > 60 && now - lastPrint >= 60) { lastPrint = now; Serial.printf("MIC* rms=%.0f pk=%d floor=%.0f thr=%.0f lf=%.2f hold=%u%s\n", rms, pk, floorV, thr, ratio, (unsigned)hold, muted ? " (muted)" : ""); }
#endif
  }
}

static void audioBegin() {
  pinMode(PA_EN, OUTPUT); digitalWrite(PA_EN, LOW);          // speaker amp off
  i2s.setPins(I2S_BCLK, I2S_LRCK, I2S_DOUT, I2S_DIN, I2S_MCLK);
  if (!i2s.begin(I2S_MODE_STD, MIC_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH)) {
    Serial.println("I2S begin failed -> skills off"); return;
  }
  delay(20);
  if (!es8311Init()) { Serial.println("ES8311 init failed -> skills off"); return; }
  g_audioOK = true;
  xTaskCreatePinnedToCore(micTask, "mic", 6144, nullptr, 3, nullptr, 0);
  Serial.println("Audio OK: mic task running (blow = skill)");
}

// ============================ button ============================
// See input.h: 25 ms debounce; hold 500 ms = long press; on attack a click waits
// 300 ms for a second click (double click = back pass to our keeper).
static BtnFSM btn;
static int pollButton(uint32_t now) {   // 0 none, 1 click, 2 long-press, 3 double-click
  bool r = digitalRead(KEY_PIN) == LOW;
  if (r != btn.raw) g_btnChangeMs = now;
  g_btnDown = r;
  return btn.feed(r, now, game);
}

void setup() {
  pinMode(PA_EN, OUTPUT); digitalWrite(PA_EN, LOW);
  pinMode(LCD_BL, OUTPUT); digitalWrite(LCD_BL, HIGH);
  pinMode(KEY_PIN, INPUT_PULLUP);
  Serial.begin(115200);
  if (!cv->begin(20000000)) Serial.println("gfx begin failed");
  panelExtraInit();
  game.init(esp_random());
  game.toMenu();
  audioBegin();
  Serial.println("Football3v3 v0.6: xG model + double-click back pass + blow fix");
}

void loop() {
  static uint32_t next = 0;
  uint32_t now = millis();
  int ev = pollButton(now);
  if (ev) {
    if (game.phase != 2) { game.menuEvent(ev); Serial.printf("menu ev=%d phase=%d sel=%d\n", ev, game.phase, game.menuSel); }
    else { game.userClick(ev); Serial.println(ev == 1 ? "click" : (ev == 2 ? "shoot" : "double: back pass")); }
  }
  game.audioOK = g_audioOK;
  game.micLevel = g_level;
  if (g_blow) {
    g_blow = false;
    if (game.phase == 2) { if (g_audioOK) { game.skillBlow(); Serial.printf("skill fired kind=%d flash=%d charges=%d\n", game.skill, game.flashKind, game.charges); } }
    else game.blowFlash = 30;
  }
  if ((int32_t)(now - next) >= 0) {
    next = now + 33;
    game.update();
    game.render();
    cv->flush();
  }
}
