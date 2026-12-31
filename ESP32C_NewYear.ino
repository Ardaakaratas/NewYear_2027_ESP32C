/*
 * ESP32-C3 Super Mini — New Year 2027 Pocket OLED Show (Soft Music-Box PWM + 4-Scene Finale!)
 *
 * Upgrades:
 *   - Soft, pleasant buzzer audio via ESP32 hardware LEDC PWM (~8.5% low duty cycle + crisp staccato)
 *     instead of harsh/loud 50% duty tone() buzzing!
 *   - After 10..1 countdown hits 0, plays a rich 4-scene animated 2027 finale show:
 *       Scene 1: Shockwave Rings + Big Fireworks + HOS GELDIN 2027
 *       Scene 2: Spinning Confetti Shower + Waving Sine-Bounce "2 0 2 7" + MUTLU YILLAR
 *       Scene 3: Lit Pine Tree + Pixel Gift Boxes + Twinkling Star + Snow
 *       Scene 4: Twinkling City Skyline Silhouette + Giant Multi-Ring Fireworks
 *
 * Wiring:
 *   GPIO 6 -> OLED SDA
 *   GPIO 7 -> OLED SCL
 *   GPIO 3 -> Button 1 (Short = Mode, Long = Play/Stop "We Wish You a Merry Christmas")
 *   GPIO 4 -> Button 2 (Long = Start 10s Countdown -> 4-Scene 2027 Finale + Song! Short = Extra Fireworks/Action)
 *   GPIO 5 -> Buzzer (+)  [Buzzer (-) -> Common GND]
 *   GPIO 8 -> Onboard Blue LED
 */

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>

#define USE_SSD1306 0

constexpr uint8_t PIN_SDA        = 6;
constexpr uint8_t PIN_SCL        = 7;
constexpr uint8_t PIN_BTN_MODE   = 3;
constexpr uint8_t PIN_BTN_ACTION = 4;
constexpr uint8_t PIN_BUZZER     = 5;
constexpr uint8_t PIN_LED        = 8; // Active LOW onboard LED

// Soft Music-Box Volume (0..127; 18 = ~7% duty cycle -> gentle, sweet, zero harsh "duuut"!)
constexpr uint8_t BUZZER_SOFT_DUTY = 18;
constexpr uint8_t BUZZER_PWM_RES   = 8;

#if USE_SSD1306
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
#else
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
#endif

// ---------- Sweet Music-Box Register Notes (Hz) ----------
constexpr uint16_t N_REST = 0;
constexpr uint16_t N_D5   = 587;
constexpr uint16_t N_E5   = 659;
constexpr uint16_t N_FS5  = 740;
constexpr uint16_t N_G5   = 784;
constexpr uint16_t N_A5   = 880;
constexpr uint16_t N_B5   = 988;
constexpr uint16_t N_C6   = 1047;
constexpr uint16_t N_D6   = 1175;
constexpr uint16_t N_E6   = 1319;
constexpr uint16_t N_G6   = 1568;

struct Note {
  uint16_t freq;
  uint16_t ms; // total beat length (we play crisp 55% chime + 45% soft decay gap!)
};

// "We Wish You a Merry Christmas" — crisp music-box pacing
const Note MERRY_CHRISTMAS[] = {
  {N_D5, 250}, {N_G5, 250}, {N_G5, 130}, {N_A5, 130}, {N_G5, 130}, {N_FS5, 130}, {N_E5, 250}, {N_E5, 250},
  {N_E5, 250}, {N_A5, 250}, {N_A5, 130}, {N_B5, 130}, {N_A5, 130}, {N_G5, 130},  {N_FS5, 250}, {N_D5, 250},
  {N_D5, 250}, {N_B5, 250}, {N_B5, 130}, {N_C6, 130}, {N_B5, 130}, {N_A5, 130},  {N_G5, 250}, {N_E5, 250},
  {N_D5, 130}, {N_D5, 130}, {N_E5, 250}, {N_A5, 250}, {N_FS5, 250}, {N_G5, 480},
  {N_D5, 250}, {N_G5, 250}, {N_G5, 250}, {N_G5, 250}, {N_FS5, 480},
  {N_FS5, 250}, {N_G5, 250}, {N_FS5, 250}, {N_E5, 250}, {N_D5, 480},
  {N_A5, 250}, {N_B5, 250}, {N_A5, 250}, {N_G5, 250}, {N_D6, 250}, {N_D5, 250},
  {N_D5, 130}, {N_D5, 130}, {N_E5, 250}, {N_A5, 250}, {N_FS5, 250}, {N_G5, 520},
  {N_REST, 450}
};
constexpr uint8_t MELODY_LEN = sizeof(MERRY_CHRISTMAS) / sizeof(MERRY_CHRISTMAS[0]);

bool musicPlaying = false;
uint8_t melodyIdx = 0;
uint32_t noteEndMs = 0;
bool noteGap = false;
uint32_t sfxEndMs = 0;

// ---------- Modes ----------
enum AppMode : uint8_t {
  MODE_COUNTDOWN = 0,
  MODE_FIREWORKS = 1,
  MODE_SNOWGLOBE = 2,
  MODE_FORTUNE   = 3,
  MODE_COUNT     = 4
};
AppMode currentMode = MODE_COUNTDOWN;

// ---------- Countdown State ----------
enum CountdownState : uint8_t {
  CD_READY     = 0,
  CD_RUNNING   = 1,
  CD_CELEBRATE = 2
};
CountdownState cdState = CD_READY;
int8_t cdSeconds = 10;
uint32_t cdTickMs = 0;
uint32_t cdCelebrateStartMs = 0;
uint32_t ledPulseUntilMs = 0;

// ---------- Snowflakes & Confetti ----------
struct Flake {
  float x, y, vy, vx;
  uint8_t size;
};
constexpr uint8_t NUM_FLAKES = 26;
Flake flakes[NUM_FLAKES];
float snowWind = 0.0f;

struct Confetti {
  float x, y, vy, phase;
  uint8_t kind; // 0=square, 1=diamond, 2=line
};
constexpr uint8_t NUM_CONFETTI = 24;
Confetti confetti[NUM_CONFETTI];

// ---------- Shockwave Rings ----------
struct Ring {
  bool active;
  uint8_t cx, cy;
  float r;
  float maxR;
};
constexpr uint8_t MAX_RINGS = 4;
Ring rings[MAX_RINGS];

// ---------- Firework Physics ----------
struct Spark {
  float x, y, vx, vy;
  uint8_t life, maxLife;
};
struct Rocket {
  bool active;
  float x, y, vy, targetY;
};
constexpr uint8_t MAX_ROCKETS = 4;
constexpr uint8_t MAX_SPARKS  = 84;
Rocket rockets[MAX_ROCKETS];
Spark  sparks[MAX_SPARKS];
uint32_t lastAutoRocketMs = 0;

// ---------- Fortune Wheel ----------
const char* FORTUNES[] = {
  "FULL AA DONEM!",
  "TEKNOFEST 1.LIK!",
  "DEVRE TEKTE OK!",
  "0 BUG 0 HATA!",
  "BOL PROJE & PARA",
  "EFSANE BIR STAJ!",
  "PCB HATASIZ!",
  "SINIRSIZ KAHVE!",
  "SUPER BIR 2027!",
  "SOLDERLOG ZIRVE!"
};
constexpr uint8_t NUM_FORTUNES = sizeof(FORTUNES) / sizeof(FORTUNES[0]);
uint8_t fortuneIdx = 0;
bool fortuneSpinning = false;
uint32_t fortuneSpinStartMs = 0;
uint32_t fortuneLastStepMs = 0;

// ---------- Buttons ----------
struct ButtonState {
  uint8_t pin;
  bool lastRaw;
  bool stable;
  uint32_t lastChangeMs;
  uint32_t pressStartMs;
  bool longHandled;
};
ButtonState btnMode   = {PIN_BTN_MODE,   true, true, 0, 0, false};
ButtonState btnAction = {PIN_BTN_ACTION, true, true, 0, 0, false};

constexpr uint32_t DEBOUNCE_MS   = 35;
constexpr uint32_t LONG_PRESS_MS = 550;

// ---------- Soft Music-Box LEDC Audio Engine ----------

void buzzerOff() {
  ledcWrite(PIN_BUZZER, 0);
}

void buzzerChime(uint16_t freq) {
  if (freq < 100) {
    buzzerOff();
    return;
  }
  ledcChangeFrequency(PIN_BUZZER, freq, BUZZER_PWM_RES);
  ledcWrite(PIN_BUZZER, BUZZER_SOFT_DUTY);
}

void startMusic() {
  musicPlaying = true;
  melodyIdx = 0;
  noteGap = false;
  noteEndMs = 0;
  sfxEndMs = 0;
  Serial.println("[AUDIO] Soft Music-Box: We Wish You a Merry Christmas");
}

void stopMusic() {
  musicPlaying = false;
  sfxEndMs = 0;
  buzzerOff();
  Serial.println("[AUDIO] Music stopped");
}

void playSoftClick(uint16_t freq, uint16_t durMs) {
  uint32_t now = millis();
  ledPulseUntilMs = now + durMs;
  digitalWrite(PIN_LED, LOW);
  if (!musicPlaying && freq > 0) {
    buzzerChime(freq);
    sfxEndMs = now + durMs;
  }
}

void updateAudioAndLed() {
  uint32_t now = millis();
  if (ledPulseUntilMs && now >= ledPulseUntilMs) {
    ledPulseUntilMs = 0;
    digitalWrite(PIN_LED, HIGH);
  }

  if (!musicPlaying) {
    if (sfxEndMs && now >= sfxEndMs) {
      sfxEndMs = 0;
      buzzerOff();
    }
    return;
  }

  if (now >= noteEndMs) {
    Note n = MERRY_CHRISTMAS[melodyIdx];
    if (!noteGap) {
      // Crisp music-box chime: sound for 52% of beat (max 155ms so zero harsh "duuut"!)
      uint16_t onMs = min<uint16_t>((uint16_t)(n.ms * 55 / 100), 155);
      if (n.freq == N_REST) {
        buzzerOff();
        onMs = n.ms;
      } else {
        buzzerChime(n.freq);
        ledPulseUntilMs = now + 35;
        digitalWrite(PIN_LED, LOW);
      }
      noteEndMs = now + onMs;
      noteGap = true;
    } else {
      // Clean silent breathing room between chimes
      buzzerOff();
      uint16_t onMs = min<uint16_t>((uint16_t)(n.ms * 55 / 100), 155);
      uint16_t offMs = (n.freq == N_REST) ? 10 : ((n.ms > onMs) ? (n.ms - onMs) : 45);
      noteEndMs = now + offMs;
      noteGap = false;
      melodyIdx = (melodyIdx + 1) % MELODY_LEN;
    }
  }
}

// ---------- Visual FX Helpers ----------

void drawMusicIcon(uint8_t x, uint8_t y) {
  if (!musicPlaying) return;
  uint8_t bob = ((millis() / 220) & 1);
  u8g2.drawDisc(x, y + 4 - bob, 1);
  u8g2.drawVLine(x + 1, y - bob, 4);
  u8g2.drawHLine(x + 1, y - bob, 3);
}

void drawTwinkleStar(uint8_t x, uint8_t y, uint8_t phase) {
  if (phase == 0) {
    u8g2.drawPixel(x, y);
  } else if (phase == 1) {
    u8g2.drawHLine(x - 1, y, 3);
    u8g2.drawVLine(x, y - 1, 3);
  } else {
    u8g2.drawHLine(x - 2, y, 5);
    u8g2.drawVLine(x, y - 2, 5);
  }
}

void spawnRing(uint8_t cx, uint8_t cy, float maxR) {
  for (uint8_t i = 0; i < MAX_RINGS; i++) {
    if (!rings[i].active) {
      rings[i].active = true;
      rings[i].cx = cx;
      rings[i].cy = cy;
      rings[i].r = 2.0f;
      rings[i].maxR = maxR;
      return;
    }
  }
}

void updateAndDrawRings() {
  for (uint8_t i = 0; i < MAX_RINGS; i++) {
    if (rings[i].active) {
      u8g2.drawCircle(rings[i].cx, rings[i].cy, (uint8_t)rings[i].r);
      rings[i].r += 1.6f;
      if (rings[i].r >= rings[i].maxR) rings[i].active = false;
    }
  }
}

void initSnowAndConfetti() {
  for (uint8_t i = 0; i < NUM_FLAKES; i++) {
    flakes[i].x = random(0, 128);
    flakes[i].y = random(0, 64);
    flakes[i].size = (i % 4 == 0) ? 2 : 1;
    flakes[i].vy = (flakes[i].size == 2) ? (0.45f + (random(0, 30) / 100.0f)) : (0.25f + (random(0, 25) / 100.0f));
    flakes[i].vx = ((int)random(-15, 16)) / 100.0f;
  }
  for (uint8_t i = 0; i < NUM_CONFETTI; i++) {
    confetti[i].x = random(0, 128);
    confetti[i].y = random(0, 64);
    confetti[i].vy = 0.55f + (random(0, 60) / 100.0f);
    confetti[i].phase = random(0, 628) / 100.0f;
    confetti[i].kind = i % 3;
  }
}

void updateSnow(float speedMult = 1.0f) {
  snowWind *= 0.96f;
  for (uint8_t i = 0; i < NUM_FLAKES; i++) {
    flakes[i].y += flakes[i].vy * speedMult;
    flakes[i].x += (flakes[i].vx + snowWind) * speedMult;
    if (flakes[i].y >= 64.0f) { flakes[i].y = 0.0f; flakes[i].x = random(0, 128); }
    if (flakes[i].x < 0.0f) flakes[i].x += 128.0f;
    if (flakes[i].x >= 128.0f) flakes[i].x -= 128.0f;
  }
}

void drawSnow(uint8_t minY = 0) {
  for (uint8_t i = 0; i < NUM_FLAKES; i++) {
    int ix = (int)flakes[i].x;
    int iy = (int)flakes[i].y;
    if (iy < minY) continue;
    if (flakes[i].size == 2) u8g2.drawBox(ix, iy, 2, 2);
    else u8g2.drawPixel(ix, iy);
  }
}

void updateAndDrawConfetti() {
  for (uint8_t i = 0; i < NUM_CONFETTI; i++) {
    confetti[i].y += confetti[i].vy;
    confetti[i].phase += 0.18f;
    confetti[i].x += sinf(confetti[i].phase) * 0.65f;
    if (confetti[i].y >= 64.0f) {
      confetti[i].y = 0.0f;
      confetti[i].x = random(2, 126);
    }
    int cx = (int)confetti[i].x;
    int cy = (int)confetti[i].y;
    if (cx < 1 || cx > 126 || cy < 1 || cy > 62) continue;

    if (confetti[i].kind == 0) {
      // Spinning little ribbon
      if (sinf(confetti[i].phase) > 0) u8g2.drawBox(cx, cy, 3, 2);
      else u8g2.drawBox(cx, cy, 2, 3);
    } else if (confetti[i].kind == 1) {
      // Tiny diamond sparkle
      u8g2.drawPixel(cx, cy - 1);
      u8g2.drawHLine(cx - 1, cy, 3);
      u8g2.drawPixel(cx, cy + 1);
    } else {
      // Diagonal streamer
      u8g2.drawLine(cx - 1, cy - 1, cx + 1, cy + 1);
    }
  }
}

void clearFireworks() {
  for (uint8_t i = 0; i < MAX_ROCKETS; i++) rockets[i].active = false;
  for (uint8_t i = 0; i < MAX_SPARKS;  i++) sparks[i].life = 0;
  for (uint8_t i = 0; i < MAX_RINGS;   i++) rings[i].active = false;
}

void explodeAt(float cx, float cy, uint8_t count) {
  spawnRing((uint8_t)constrain((int)cx, 6, 122), (uint8_t)constrain((int)cy, 6, 58), 16.0f);
  uint8_t spawned = 0;
  for (uint8_t i = 0; i < MAX_SPARKS && spawned < count; i++) {
    if (sparks[i].life == 0) {
      float angle = ((float)spawned / (float)count) * 6.28318f + (random(-15, 16) / 100.0f);
      float speed = 0.75f + (random(0, 175) / 100.0f);
      sparks[i].x = cx;
      sparks[i].y = cy;
      sparks[i].vx = cosf(angle) * speed;
      sparks[i].vy = sinf(angle) * speed - 0.25f;
      sparks[i].maxLife = random(18, 34);
      sparks[i].life = sparks[i].maxLife;
      spawned++;
    }
  }
}

void launchRocket(int16_t forceX = -1) {
  for (uint8_t i = 0; i < MAX_ROCKETS; i++) {
    if (!rockets[i].active) {
      rockets[i].active = true;
      rockets[i].x = (forceX >= 0) ? (float)forceX : (float)random(16, 112);
      rockets[i].y = 63.0f;
      rockets[i].vy = -(2.1f + (random(0, 75) / 100.0f));
      rockets[i].targetY = (float)random(10, 32);
      return;
    }
  }
}

void updateFireworks() {
  for (uint8_t i = 0; i < MAX_ROCKETS; i++) {
    if (rockets[i].active) {
      rockets[i].y += rockets[i].vy;
      if (rockets[i].y <= rockets[i].targetY) {
        rockets[i].active = false;
        explodeAt(rockets[i].x, rockets[i].y, 22);
      }
    }
  }
  for (uint8_t i = 0; i < MAX_SPARKS; i++) {
    if (sparks[i].life > 0) {
      sparks[i].x += sparks[i].vx;
      sparks[i].y += sparks[i].vy;
      sparks[i].vy += 0.055f;
      sparks[i].vx *= 0.97f;
      sparks[i].life--;
    }
  }
}

void drawFireworks() {
  updateAndDrawRings();
  for (uint8_t i = 0; i < MAX_ROCKETS; i++) {
    if (rockets[i].active) {
      int rx = (int)rockets[i].x;
      int ry = (int)rockets[i].y;
      u8g2.drawVLine(rx, ry, 5);
      u8g2.drawPixel(rx - 1, ry + 1);
      u8g2.drawPixel(rx + 1, ry + 1);
    }
  }
  for (uint8_t i = 0; i < MAX_SPARKS; i++) {
    if (sparks[i].life > 0) {
      int sx = (int)sparks[i].x;
      int sy = (int)sparks[i].y;
      if (sx < 0 || sx >= 128 || sy < 0 || sy >= 64) continue;
      if (sparks[i].life > 14) u8g2.drawBox(sx, sy, 2, 2);
      else if (sparks[i].life > 5 || ((sparks[i].life & 1) == 0)) u8g2.drawPixel(sx, sy);
    }
  }
}

void drawGiftBox(uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
  u8g2.drawFrame(x, y, w, h);
  u8g2.drawVLine(x + w / 2, y, h);
  u8g2.drawHLine(x, y + h / 2, w);
  // Cute bow on top
  u8g2.drawPixel(x + w / 2 - 2, y - 1);
  u8g2.drawPixel(x + w / 2 - 1, y - 2);
  u8g2.drawPixel(x + w / 2 + 1, y - 2);
  u8g2.drawPixel(x + w / 2 + 2, y - 1);
}

void drawCitySkyline(uint32_t now) {
  // Compact pixel-art city buildings across bottom y=44..63
  struct Bldg { uint8_t x, w, h; };
  const Bldg bldgs[] = {
    {0, 14, 15}, {15, 11, 21}, {27, 16, 13}, {44, 12, 23},
    {57, 15, 16}, {73, 13, 22}, {87, 14, 14}, {102, 12, 19}, {115, 13, 15}
  };
  for (uint8_t i = 0; i < 9; i++) {
    uint8_t topY = 64 - bldgs[i].h;
    u8g2.drawBox(bldgs[i].x, topY, bldgs[i].w, bldgs[i].h);
    // Twinkling lighted apartment windows!
    u8g2.setDrawColor(0);
    for (uint8_t wy = topY + 2; wy < 61; wy += 4) {
      for (uint8_t wx = bldgs[i].x + 2; wx < bldgs[i].x + bldgs[i].w - 2; wx += 4) {
        if (((wx + wy + (now / 600)) % 3) != 0) {
          u8g2.drawBox(wx, wy, 2, 2);
        }
      }
    }
    u8g2.setDrawColor(1);
  }
}

void startFakeCountdown() {
  stopMusic();
  cdState = CD_RUNNING;
  cdSeconds = 10;
  cdTickMs = millis();
  clearFireworks();
  playSoftClick(N_A5, 30);
  Serial.println("[NY2027] 10-second countdown STARTED!");
}

// ---------- Rich 4-Scene 2027 Finale ----------

void drawCelebrateShow(uint32_t now) {
  uint32_t sinceStart = now - cdCelebrateStartMs;
  uint8_t scene = (sinceStart / 4200) % 4; // Rotates smoothly through 4 rich visual scenes!

  if (scene == 0) {
    // SCENE 1: Shockwave Rings + Multi-Wave Fireworks + HOS GELDIN 2027
    if (now - lastAutoRocketMs >= 460) {
      lastAutoRocketMs = now;
      launchRocket();
    }
    updateFireworks();
    drawFireworks();

    // Animated double-framed celebratory card
    u8g2.setDrawColor(0);
    u8g2.drawRBox(14, 12, 100, 41, 6);
    u8g2.setDrawColor(1);
    u8g2.drawRFrame(14, 12, 100, 41, 6);
    if (((now / 260) & 1) == 0) u8g2.drawRFrame(16, 14, 96, 37, 4);

    u8g2.setFont(u8g2_font_6x10_tf);
    const char* topTxt = (((now / 400) & 1) == 0) ? "* HOS GELDIN *" : "YENI YIL 2027!";
    u8g2.drawStr((128 - u8g2.getStrWidth(topTxt)) / 2, 25, topTxt);

    u8g2.setFont(u8g2_font_logisoso20_tn);
    u8g2.drawStr((128 - u8g2.getStrWidth("2027")) / 2, 48, "2027");
    drawMusicIcon(103, 39);
  }
  else if (scene == 1) {
    // SCENE 2: Spinning Confetti Shower + Sine-Wave Bouncing "2 0 2 7" + MUTLU YILLAR!
    updateAndDrawConfetti();

    // Top inverted festive ribbon
    u8g2.drawBox(0, 0, 128, 12);
    u8g2.setDrawColor(0);
    u8g2.setFont(u8g2_font_6x10_tf);
    const char* rib = "* MUTLU YILLAR! *";
    u8g2.drawStr((128 - u8g2.getStrWidth(rib)) / 2, 10, rib);
    drawMusicIcon(118, 3);
    u8g2.setDrawColor(1);

    // Waving/bouncing big "2 0 2 7" digits!
    const char* digits[4] = {"2", "0", "2", "7"};
    u8g2.setFont(u8g2_font_logisoso24_tn);
    float t = now / 180.0f;
    for (uint8_t i = 0; i < 4; i++) {
      int dy = (int)(sinf(t + i * 0.9f) * 5.0f);
      uint8_t dx = 22 + i * 23;
      // Dark halo behind each digit so it stays ultra sharp over confetti
      u8g2.setDrawColor(0);
      u8g2.drawBox(dx - 2, 22 + dy, 19, 26);
      u8g2.setDrawColor(1);
      u8g2.drawStr(dx, 45 + dy, digits[i]);
    }

    // Twinkling corner stars + joyful footer
    uint8_t st = (now / 180) % 3;
    drawTwinkleStar(9, 28, st);
    drawTwinkleStar(118, 30, (st + 1) % 3);
    u8g2.setFont(u8g2_font_5x7_tf);
    const char* sub = "SAGLIK * BASARI * HUZUR";
    u8g2.setDrawColor(0);
    u8g2.drawBox(4, 54, 120, 10);
    u8g2.setDrawColor(1);
    u8g2.drawStr((128 - u8g2.getStrWidth(sub)) / 2, 62, sub);
  }
  else if (scene == 2) {
    // SCENE 3: Glowing Christmas Tree + Pixel Gift Boxes + Snow + Twinkling Star!
    updateSnow(1.1f);
    drawSnow(0);

    // Snowy floor
    u8g2.drawHLine(0, 62, 128);
    u8g2.drawHLine(0, 63, 128);

    // Big decorated pine tree (center)
    u8g2.drawTriangle(64, 12, 48, 30, 80, 30);
    u8g2.drawTriangle(64, 21, 43, 41, 85, 41);
    u8g2.drawTriangle(64, 31, 38, 54, 90, 54);
    u8g2.drawBox(60, 54, 8, 8);

    // Radiant animated star on top
    uint8_t st = (now / 160) % 3;
    drawTwinkleStar(64, 8, st);
    drawTwinkleStar(16, 14, (st + 1) % 3);
    drawTwinkleStar(112, 12, (st + 2) % 3);

    // Blinking tree lights
    u8g2.setDrawColor(0);
    if (((now / 260) & 1) == 0) {
      u8g2.drawDisc(58, 25, 1); u8g2.drawDisc(70, 35, 1);
      u8g2.drawDisc(53, 46, 1); u8g2.drawDisc(74, 48, 1); u8g2.drawDisc(64, 40, 1);
    } else {
      u8g2.drawDisc(69, 24, 1); u8g2.drawDisc(55, 36, 1);
      u8g2.drawDisc(64, 47, 1); u8g2.drawDisc(47, 50, 1); u8g2.drawDisc(79, 50, 1);
    }
    u8g2.setDrawColor(1);

    // Cute gift boxes left & right of tree
    drawGiftBox(16, 51, 13, 11);
    drawGiftBox(98, 49, 15, 13);

    // Side festive text
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(5, 32, "2027");
    u8g2.drawStr(98, 32, "2027");
    drawMusicIcon(120, 3);
  }
  else {
    // SCENE 4: Twinkling City Skyline Silhouette + Giant Night-Sky Fireworks!
    if (now - lastAutoRocketMs >= 420) {
      lastAutoRocketMs = now;
      launchRocket();
    }
    updateFireworks();
    drawFireworks();
    drawCitySkyline(now);

    // Clean glowing banner floating at top of night sky
    u8g2.setDrawColor(0);
    u8g2.drawRBox(10, 1, 108, 11, 3);
    u8g2.setDrawColor(1);
    u8g2.setFont(u8g2_font_5x7_tf);
    const char* skyTxt = "NICE GUZEL YILLARA 2027";
    u8g2.drawStr((128 - u8g2.getStrWidth(skyTxt)) / 2, 9, skyTxt);
    drawMusicIcon(120, 14);
  }
}

// ---------- Mode Renderers ----------

void drawModeCountdown() {
  uint32_t now = millis();

  if (cdState == CD_READY) {
    updateSnow(1.0f);
    drawSnow(13);

    u8g2.drawBox(0, 0, 128, 12);
    u8g2.setDrawColor(0);
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(17, 10, "* YILBASI 2027 *");
    drawMusicIcon(118, 3);
    u8g2.setDrawColor(1);

    u8g2.setFont(u8g2_font_logisoso22_tn);
    const char* clk = "00:00:10";
    u8g2.drawStr((128 - u8g2.getStrWidth(clk)) / 2, 43, clk);

    u8g2.drawHLine(10, 50, 108);
    u8g2.setFont(u8g2_font_5x7_tf);
    const char* sub = "2027'YE HAZIR";
    u8g2.drawStr((128 - u8g2.getStrWidth(sub)) / 2, 61, sub);

    if (((now / 500) & 1) == 0) u8g2.drawDisc(121, 58, 2);
    return;
  }

  if (cdState == CD_RUNNING) {
    uint32_t elapsed = now - cdTickMs;
    if (elapsed >= 1000) {
      cdTickMs += 1000;
      cdSeconds--;
      if (cdSeconds <= 0) {
        cdState = CD_CELEBRATE;
        cdCelebrateStartMs = now;
        spawnRing(64, 32, 62.0f);
        explodeAt(28, 22, 24);
        explodeAt(100, 20, 24);
        launchRocket(64);
        startMusic();
        Serial.println("[NY2027] *** HOS GELDIN 2027! ***");
        return;
      } else {
        // Sweet crisp clock tick (25-45ms soft chime, zero harsh buzz!)
        playSoftClick((cdSeconds <= 3) ? N_E6 : N_A5, (cdSeconds <= 3) ? 45 : 25);
        Serial.printf("[NY2027] T-%d\n", cdSeconds);
      }
      elapsed = now - cdTickMs;
    }

    updateSnow(1.4f + (10 - cdSeconds) * 0.25f);
    drawSnow(0);

    bool flashInvert = (cdSeconds <= 3 && elapsed < 95);
    if (flashInvert) {
      u8g2.drawBox(0, 0, 128, 64);
      u8g2.setDrawColor(0);
    }

    u8g2.setFont(u8g2_font_6x10_tf);
    const char* hdr = (cdSeconds <= 3) ? "SON SANIYELER!" : "2027'YE KALAN";
    u8g2.drawStr((128 - u8g2.getStrWidth(hdr)) / 2, 10, hdr);

    char numBuf[8];
    snprintf(numBuf, sizeof(numBuf), "%d", (int)cdSeconds);
    u8g2.setFont(u8g2_font_logisoso38_tn);
    u8g2.drawStr((128 - u8g2.getStrWidth(numBuf)) / 2, 53, numBuf);

    uint32_t clampedEl = (elapsed > 1000) ? 1000 : elapsed;
    uint8_t barW = (uint8_t)map((long)clampedEl, 0, 1000, 120, 0);
    u8g2.drawFrame(4, 58, 120, 5);
    if (barW > 0) u8g2.drawBox(4, 58, barW, 5);

    if (flashInvert) u8g2.setDrawColor(1);
    return;
  }

  drawCelebrateShow(now);
}

void drawModeFireworks() {
  uint32_t now = millis();
  if (now - lastAutoRocketMs >= 620) {
    lastAutoRocketMs = now;
    launchRocket();
  }
  updateFireworks();
  drawFireworks();
  drawCitySkyline(now);
  drawMusicIcon(120, 3);
}

void drawModeSnowGlobe() {
  uint32_t now = millis();
  updateSnow(1.0f);
  drawSnow(12);

  u8g2.drawBox(0, 0, 128, 11);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_5x7_tf);
  const char* msg = "  * MERRY CHRISTMAS & MUTLU 2027 *  ";
  int msgW = u8g2.getStrWidth(msg);
  int offset = (now / 45) % msgW;
  u8g2.drawStr(-offset, 8, msg);
  u8g2.drawStr(msgW - offset, 8, msg);
  u8g2.setDrawColor(1);

  u8g2.drawHLine(0, 62, 128);
  u8g2.drawHLine(0, 63, 128);

  u8g2.drawTriangle(64, 17, 49, 34, 79, 34);
  u8g2.drawTriangle(64, 26, 44, 44, 84, 44);
  u8g2.drawTriangle(64, 35, 39, 55, 89, 55);
  u8g2.drawBox(60, 55, 8, 7);

  drawTwinkleStar(64, 14, (now / 180) % 3);

  u8g2.setDrawColor(0);
  if (((now / 300) & 1) == 0) {
    u8g2.drawDisc(60, 30, 1); u8g2.drawDisc(69, 39, 1);
    u8g2.drawDisc(55, 48, 1); u8g2.drawDisc(73, 50, 1);
  } else {
    u8g2.drawDisc(67, 29, 1); u8g2.drawDisc(57, 39, 1);
    u8g2.drawDisc(65, 47, 1); u8g2.drawDisc(49, 51, 1);
  }
  u8g2.setDrawColor(1);

  drawGiftBox(15, 51, 12, 11);
  drawGiftBox(100, 51, 12, 11);

  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(8, 38, "20");
  u8g2.drawStr(106, 38, "27");
  drawMusicIcon(118, 16);
}

void drawModeFortune() {
  uint32_t now = millis();
  updateSnow(0.7f);
  drawSnow(14);

  u8g2.drawBox(0, 0, 128, 12);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(16, 10, "2027 SANS CARKI");
  drawMusicIcon(118, 3);
  u8g2.setDrawColor(1);

  if (fortuneSpinning) {
    uint32_t elapsed = now - fortuneSpinStartMs;
    uint16_t stepDelay = 55 + (elapsed / 8);
    if (now - fortuneLastStepMs >= stepDelay) {
      fortuneLastStepMs = now;
      fortuneIdx = (fortuneIdx + 1) % NUM_FORTUNES;
      playSoftClick(820 + (fortuneIdx * 35), 14);
    }
    if (elapsed >= 1600) {
      fortuneSpinning = false;
      playSoftClick(N_E6, 65);
    }
  }

  u8g2.setDrawColor(0);
  u8g2.drawRBox(4, 21, 120, 26, 4);
  u8g2.setDrawColor(1);
  u8g2.drawRFrame(4, 21, 120, 26, 4);

  const char* txt = FORTUNES[fortuneIdx];
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr((128 - u8g2.getStrWidth(txt)) / 2, 38, txt);

  u8g2.setFont(u8g2_font_5x7_tf);
  const char* hint = fortuneSpinning ? "CEVRILIYOR..." : "BUTON 2: CEVIR!";
  u8g2.drawStr((128 - u8g2.getStrWidth(hint)) / 2, 60, hint);
}

// ---------- Buttons ----------

uint8_t pollButton(ButtonState& b) {
  bool raw = digitalRead(b.pin);
  uint32_t now = millis();

  if (raw != b.lastRaw) {
    b.lastRaw = raw;
    b.lastChangeMs = now;
  }

  if ((now - b.lastChangeMs) >= DEBOUNCE_MS) {
    if (raw != b.stable) {
      b.stable = raw;
      if (!b.stable) {
        b.pressStartMs = now;
        b.longHandled = false;
      } else {
        if (!b.longHandled) return 1;
      }
    } else if (!b.stable && !b.longHandled && (now - b.pressStartMs) >= LONG_PRESS_MS) {
      b.longHandled = true;
      return 2;
    }
  }
  return 0;
}

void handleButtons() {
  uint8_t evMode = pollButton(btnMode);
  if (evMode == 2) {
    if (musicPlaying) stopMusic();
    else startMusic();
  } else if (evMode == 1) {
    currentMode = (AppMode)((currentMode + 1) % MODE_COUNT);
    if (currentMode == MODE_COUNTDOWN) {
      cdState = CD_READY;
      cdSeconds = 10;
    } else if (currentMode == MODE_FIREWORKS) {
      launchRocket(64);
    }
    playSoftClick(N_C6, 16);
  }

  uint8_t evAct = pollButton(btnAction);
  if (evAct == 2) {
    currentMode = MODE_COUNTDOWN;
    startFakeCountdown();
  } else if (evAct == 1) {
    if (currentMode == MODE_COUNTDOWN) {
      if (cdState == CD_CELEBRATE) {
        launchRocket();
        launchRocket();
        spawnRing(random(24, 104), random(14, 48), 22.0f);
        playSoftClick(N_G6, 18);
      } else if (cdState == CD_READY) {
        snowWind = 1.6f;
        playSoftClick(N_A5, 16);
      }
    } else if (currentMode == MODE_FIREWORKS) {
      launchRocket();
      launchRocket();
      playSoftClick(N_G6, 18);
    } else if (currentMode == MODE_SNOWGLOBE) {
      snowWind = (random(0, 2) == 0) ? 2.4f : -2.4f;
      playSoftClick(N_B5, 16);
    } else if (currentMode == MODE_FORTUNE) {
      fortuneSpinning = true;
      fortuneSpinStartMs = millis();
      fortuneLastStepMs = millis();
      fortuneIdx = random(0, NUM_FORTUNES);
    }
  }
}

// ---------- Setup & Loop ----------

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== ESP32-C3 New Year 2027 (Soft Music-Box + 4-Scene Finale) ===");

  pinMode(PIN_BTN_MODE,   INPUT_PULLUP);
  pinMode(PIN_BTN_ACTION, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH);

  // Attach hardware LEDC PWM for soft, crisp music-box chime control
  ledcAttach(PIN_BUZZER, 1000, BUZZER_PWM_RES);
  buzzerOff();

  randomSeed((uint32_t)esp_random());

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);

  uint8_t oledAddr = 0x3C;
  for (uint8_t a : {0x3C, 0x3D}) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      oledAddr = a;
      Serial.printf("[I2C] OLED ready at 0x%02X\n", a);
      break;
    }
  }

  u8g2.setI2CAddress(oledAddr << 1);
  u8g2.begin();
  initSnowAndConfetti();
  clearFireworks();
}

void loop() {
  handleButtons();
  updateAudioAndLed();

  static uint32_t lastFrameMs = 0;
  if (millis() - lastFrameMs >= 33) {
    lastFrameMs = millis();
    u8g2.clearBuffer();
    switch (currentMode) {
      case MODE_COUNTDOWN: drawModeCountdown(); break;
      case MODE_FIREWORKS: drawModeFireworks(); break;
      case MODE_SNOWGLOBE: drawModeSnowGlobe(); break;
      case MODE_FORTUNE:   drawModeFortune();   break;
      default: break;
    }
    u8g2.sendBuffer();
  }
}
