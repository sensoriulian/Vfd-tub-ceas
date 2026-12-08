/*
 * VFD tub ceas — Futaba 15-MT-35G
 * ESP32 DevKit V4 + 4x 74HC595D + 4x TD62783AD + RTC DS3231
 *
 * Placa: "ESP32 Dev Module", Arduino core ESP32 3.x
 * Biblioteci: RTClib (Adafruit)
 *
 * Afișaj (14 cifre S1..S14):  DD.MM.YY  HH.MM.SS
 *
 * TEST_MODE 1: aprinde pe rând fiecare anod pe toate cifrele și scrie pe
 * Serial (115200) ce canal/pin e activ. Folosit ca să confirmi ordinea a–g.
 */

#include <Wire.h>
#include <RTClib.h>
#include <WiFi.h>
#include <time.h>
#include "soc/gpio_reg.h"

// ------------------------------------------------------------ configurare
#define TEST_MODE 0

const char *WIFI_SSID = "";            // gol = fără NTP, doar RTC
const char *WIFI_PASS = "";
const char *TZ_INFO   = "EET-2EEST,M3.5.0/3,M10.5.0/4";  // București

const int PIN_DATA  = 25;   // 74HC595 #0 pin 14 (DS)
const int PIN_CLK   = 26;   // toate pin 11 (SHCP)
const int PIN_LATCH = 27;   // toate pin 12 (STCP)

const uint32_t REFRESH_HZ = 100;  // cadre complete pe secundă

// ------------------------------------------------------------ alocare canale
// Canal n = registrul n/8, ieșirea Q(n%8). Vezi docs/HARDWARE.md §3.
const uint8_t NUM_GRIDS = 15;
// grid[0] = G0 (pin 3, simboluri), grid[1..14] = S1..S14
const uint8_t GRID_CH[NUM_GRIDS] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};

enum { SEG_A, SEG_B, SEG_C, SEG_D, SEG_E, SEG_F, SEG_G, SEG_DP, SEG_COMMA, SEG_APOS, NUM_SEGS };
// Dacă TEST_MODE arată altă ordine, schimbi doar aici.
const uint8_t SEG_CH[NUM_SEGS] = {
  16,  // a  - pin 22 sus
  17,  // b  - pin 23 dreapta sus
  18,  // c  - pin 24 dreapta jos
  19,  // d  - pin 7  jos          (de verificat)
  20,  // e  - pin 8  stânga jos   (de verificat)
  21,  // f  - pin 9  stânga sus   (de verificat)
  22,  // g  - pin 2  mijloc       (probabil)
  23,  // dp - pin 25 punct
  24,  // ,  - pin 26 virgulă
  25,  // '  - pin 10 apostrof
};
const char *SEG_NAME[NUM_SEGS] = {"a", "b", "c", "d", "e", "f", "g", "punct", "virgula", "apostrof"};
const uint8_t SEG_VFD_PIN[NUM_SEGS] = {22, 23, 24, 7, 8, 9, 2, 25, 26, 10};

// ------------------------------------------------------------ font 7 segmente
// bit0=a ... bit6=g
const uint8_t FONT_DIGIT[10] = {
  0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
};
const uint8_t FONT_MINUS = 0x40;
const uint8_t FONT_BLANK = 0x00;

// ------------------------------------------------------------ buffer afișaj
// Pentru fiecare grilă: masca anozilor (bit i = SEG_i).
volatile uint16_t frame[NUM_GRIDS];
volatile uint32_t gridWord[NUM_GRIDS];  // cuvântul de 32 biți precalculat

RTC_DS3231 rtc;
bool rtcOk = false;
hw_timer_t *timer = nullptr;

static inline uint32_t buildWord(uint8_t grid, uint16_t segMask) {
  uint32_t w = 1UL << GRID_CH[grid];
  for (uint8_t s = 0; s < NUM_SEGS; s++)
    if (segMask & (1u << s)) w |= 1UL << SEG_CH[s];
  return w;
}

void commitFrame() {
  for (uint8_t g = 0; g < NUM_GRIDS; g++) gridWord[g] = buildWord(g, frame[g]);
}

// ------------------------------------------------------------ ieșire rapidă
static inline void IRAM_ATTR pinHi(int p) { REG_WRITE(GPIO_OUT_W1TS_REG, 1UL << p); }
static inline void IRAM_ATTR pinLo(int p) { REG_WRITE(GPIO_OUT_W1TC_REG, 1UL << p); }

// Bitul 31 iese primul -> ajunge în R3 Q7; bitul 0 ajunge în R0 Q0.
static void IRAM_ATTR shiftWord(uint32_t w) {
  for (int8_t i = 31; i >= 0; i--) {
    if (w & (1UL << i)) pinHi(PIN_DATA); else pinLo(PIN_DATA);
    pinHi(PIN_CLK);
    pinLo(PIN_CLK);
  }
  pinHi(PIN_LATCH);
  pinLo(PIN_LATCH);
}

// Două faze pe grilă: stins (anti-ghosting), apoi grila activă.
static volatile uint8_t isrGrid = 0;
static volatile bool isrBlank = true;

void IRAM_ATTR onTimer() {
  if (isrBlank) {
    shiftWord(0);
  } else {
    shiftWord(gridWord[isrGrid]);
    isrGrid = (isrGrid + 1) % NUM_GRIDS;
  }
  isrBlank = !isrBlank;
}

// ------------------------------------------------------------ text pe afișaj
void clearFrame() {
  for (uint8_t g = 0; g < NUM_GRIDS; g++) frame[g] = 0;
}

void putDigit(uint8_t pos, int8_t d, bool dot = false) {   // pos 1..14
  if (pos < 1 || pos > 14) return;
  uint16_t m = (d < 0) ? FONT_BLANK : FONT_DIGIT[d];
  if (dot) m |= 1u << SEG_DP;
  frame[pos] = m;
}

void showDateTime(int dd, int mo, int yy, int hh, int mi, int ss) {
  clearFrame();
  // S1..S6: DD.MM.YY
  putDigit(1, dd / 10);      putDigit(2, dd % 10, true);
  putDigit(3, mo / 10);      putDigit(4, mo % 10, true);
  putDigit(5, (yy / 10) % 10); putDigit(6, yy % 10);
  // S7, S8 libere
  // S9..S14: HH.MM.SS
  putDigit(9, hh / 10);      putDigit(10, hh % 10, true);
  putDigit(11, mi / 10);     putDigit(12, mi % 10, true);
  putDigit(13, ss / 10);     putDigit(14, ss % 10);
  commitFrame();
}

void showDashes() {
  clearFrame();
  for (uint8_t p = 1; p <= 14; p++) frame[p] = FONT_MINUS;
  commitFrame();
}

// ------------------------------------------------------------ NTP -> RTC
void syncFromNtp() {
  if (strlen(WIFI_SSID) == 0) return;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) delay(250);
  if (WiFi.status() != WL_CONNECTED) { Serial.println("WiFi: nu s-a conectat"); return; }

  configTzTime(TZ_INFO, "pool.ntp.org", "time.google.com");
  struct tm t;
  if (getLocalTime(&t, 10000) && rtcOk) {
    rtc.adjust(DateTime(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec));
    Serial.println("RTC sincronizat din NTP (ora locală)");
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

// ------------------------------------------------------------ test segmente
void runTestMode() {
  for (uint8_t s = 0; s < NUM_SEGS; s++) {
    clearFrame();
    for (uint8_t g = 0; g < NUM_GRIDS; g++) frame[g] = 1u << s;
    commitFrame();
    Serial.printf("Segment %-8s  canal %2u  pin VFD %2u\n", SEG_NAME[s], SEG_CH[s], SEG_VFD_PIN[s]);
    delay(2500);
  }
  // apoi cifrele 0..9 pe toate pozițiile
  for (uint8_t d = 0; d < 10; d++) {
    clearFrame();
    for (uint8_t p = 1; p <= 14; p++) frame[p] = FONT_DIGIT[d];
    commitFrame();
    Serial.printf("Cifra %u\n", d);
    delay(1500);
  }
}

// ------------------------------------------------------------ setup / loop
void setup() {
  Serial.begin(115200);

  pinMode(PIN_DATA, OUTPUT);
  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_LATCH, OUTPUT);
  pinLo(PIN_CLK);
  pinLo(PIN_LATCH);
  shiftWord(0);          // totul stins la pornire

  showDashes();

  // 2 faze x 15 grile x REFRESH_HZ
  timer = timerBegin(1000000);                 // 1 MHz
  timerAttachInterrupt(timer, &onTimer);
  timerAlarm(timer, 1000000UL / (2UL * NUM_GRIDS * REFRESH_HZ), true, 0);

  Wire.begin(21, 22);
  rtcOk = rtc.begin();
  Serial.println(rtcOk ? "RTC DS3231 găsit" : "RTC DS3231 NU răspunde");
  if (rtcOk && rtc.lostPower()) {
    Serial.println("RTC a pierdut ora, setez ora compilării");
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }

  syncFromNtp();
}

void loop() {
#if TEST_MODE
  runTestMode();
#else
  static uint32_t last = 0;
  if (millis() - last >= 200) {
    last = millis();
    if (rtcOk) {
      DateTime n = rtc.now();
      showDateTime(n.day(), n.month(), n.year() % 100, n.hour(), n.minute(), n.second());
    } else {
      showDashes();
    }
  }
#endif
}
