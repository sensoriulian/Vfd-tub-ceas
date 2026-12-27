/*
 * VFD tub ceas — Futaba 15-MT-35G  •  firmware v2.0
 * ESP32 DevKit V4 + 4x 74HC595D + 4x TD62783AD + RTC DS3231 + DHT22 + 3 butoane
 *
 * Arduino core ESP32 3.x  •  Placa: "ESP32 Dev Module"
 * Partition Scheme: "Minimal SPIFFS (1.9MB APP with OTA)"   <-- obligatoriu (BLE + WiFi + OTA)
 * Biblioteci: RTClib, DHT sensor library, Adafruit Unified Sensor, ArduinoJson (7.x)
 *
 * Funcții:
 *  - afișaj alternativ: ceas+dată (cs secunde) / temperatură+umiditate (ts secunde)
 *  - luminozitate PWM pe OE (GPIO 14), mod de noapte (oprit sau atenuat între ore)
 *  - butoane: BTN1 (GPIO32) Wi-Fi on/off  |  BTN2 (GPIO33) Bluetooth on/off  |  BTN3 (GPIO19) display on/off
 *             BTN1 ținut 5 s = șterge rețeaua Wi-Fi salvată (pornește în mod AP)
 *  - Wi-Fi: client (STA) cu rețeaua salvată sau punct de acces "VFD-Ceas" / parola "vfdceas1"
 *           http://vfd-ceas.local sau http://192.168.4.1 (mod AP) — pagină de setări + API JSON
 *  - Bluetooth LE: același API JSON (aplicația Android)
 *  - OTA: POST multipart la /update (aplicația sau pagina web) + ArduinoOTA (Arduino IDE)
 *  - sincronizare NTP automată când e pe Wi-Fi client; RTC-ul ține ora în UTC
 *
 * Poziția de simboluri din stânga (grila G0, pinul 3) arată starea:
 *   "I"  = Wi-Fi conectat la router     "II" = telefon conectat pe Bluetooth     "E" = eroare RTC/DHT
 */

#include <Wire.h>
#include <RTClib.h>
#include <DHT.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <time.h>
#include <sys/time.h>
#include "esp_sntp.h"
#include "soc/gpio_reg.h"

#define FW_VERSION "2.1.0"
#define TEST_MODE 0   // 1 = aprinde pe rând fiecare anod (verificarea ordinii a–g)

// ============================================================ pini
const int PIN_DATA  = 25;   // 74HC595 #0 pin 14 (DS)
const int PIN_CLK   = 26;   // toate pin 11 (SHCP)
const int PIN_LATCH = 27;   // toate pin 12 (STCP)
const int PIN_OE    = 14;   // toate pin 13 (OE) — activ LOW, PWM luminozitate
const int PIN_DHT   = 4;
const int PIN_BTN_WIFI = 32;
const int PIN_BTN_BT   = 33;
const int PIN_BTN_DISP = 19;

const char *AP_SSID = "VFD-Ceas";
const char *AP_PASS = "vfdceas1";
const char *HOSTNAME = "vfd-ceas";

#define BLE_SVC_UUID    "6e7a0001-5c2d-4f3a-9b6e-56464443ea01"
#define BLE_CMD_UUID    "6e7a0002-5c2d-4f3a-9b6e-56464443ea01"
#define BLE_STATUS_UUID "6e7a0003-5c2d-4f3a-9b6e-56464443ea01"

// ============================================================ alocare canale (docs/HARDWARE.md §3)
const uint8_t NUM_GRIDS = 15;   // grid[0] = G0 (pin 3), grid[1..14] = S1..S14
const uint8_t GRID_CH[NUM_GRIDS] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};

enum { SEG_A, SEG_B, SEG_C, SEG_D, SEG_E, SEG_F, SEG_G, SEG_DP, SEG_COMMA, SEG_APOS, NUM_SEGS };
const uint8_t SEG_CH[NUM_SEGS] = {
  16,  // a  - pin 22
  17,  // b  - pin 23
  18,  // c  - pin 24
  19,  // d  - pin 7   (de verificat cu TEST_MODE)
  20,  // e  - pin 8   (de verificat)
  21,  // f  - pin 9   (de verificat)
  22,  // g  - pin 2   (probabil)
  23,  // dp - pin 25
  24,  // ,  - pin 26
  25,  // '  - pin 10
};
const char *SEG_NAME[NUM_SEGS] = {"a", "b", "c", "d", "e", "f", "g", "punct", "virgula", "apostrof"};
const uint8_t SEG_VFD_PIN[NUM_SEGS] = {22, 23, 24, 7, 8, 9, 2, 25, 26, 10};

// Simbolurile poziției G0 (din notițe: 3+2="I", 3+9="II", 3+7="E", 3+8="—")
const uint16_t G0_WIFI = 1u << SEG_G;   // pin 2 -> "I"
const uint16_t G0_BLE  = 1u << SEG_F;   // pin 9 -> "II"
const uint16_t G0_ERR  = 1u << SEG_D;   // pin 7 -> "E"

// ============================================================ font 7 segmente (bit0=a ... bit6=g)
uint8_t glyph(char c) {
  switch (c) {
    case '0': return 0x3F; case '1': return 0x06; case '2': return 0x5B; case '3': return 0x4F;
    case '4': return 0x66; case '5': return 0x6D; case '6': return 0x7D; case '7': return 0x07;
    case '8': return 0x7F; case '9': return 0x6F;
    case '-': return 0x40; case '_': return 0x08; case '*': return 0x63;  // * = grad
    case 'A': case 'a': return 0x77; case 'b': case 'B': return 0x7C;
    case 'C': return 0x39; case 'c': return 0x58; case 'd': case 'D': return 0x5E;
    case 'E': case 'e': return 0x79; case 'F': case 'f': return 0x71;
    case 'H': return 0x76; case 'h': return 0x74; case 'I': case 'i': return 0x06;
    case 'L': case 'l': return 0x38; case 'n': case 'N': return 0x54;
    case 'o': case 'O': return 0x5C; case 'P': case 'p': return 0x73;
    case 'r': case 'R': return 0x50; case 'S': case 's': return 0x6D;
    case 't': case 'T': return 0x78; case 'U': return 0x3E; case 'u': return 0x1C;
    case 'y': case 'Y': return 0x6E;
    default: return 0x00;
  }
}

// ============================================================ configurare (NVS)
struct Config {
  uint8_t  clockSec  = 10;     // cât stă ceasul pe ecran (0 = niciodată)
  uint8_t  tempSec   = 5;      // cât stă temperatura (0 = niciodată)
  uint8_t  bright    = 10;     // 1..10
  bool     showDate  = true;   // data pe pagina de ceas
  uint8_t  clkFmt    = 1;      // 0 = HH.MM.SS + DD.MM.YY   1 = HH.MM + DD.MM.YYYY
  bool     timeFirst = true;   // ora înaintea datei
  bool     dispOn    = true;
  bool     statusSym = true;   // simbolurile din poziția G0
  float    tempOff   = 0.0f;   // corecție temperatură
  bool     nightOn   = false;
  uint8_t  nightFrom = 23;
  uint8_t  nightTo   = 7;
  uint8_t  nightBr   = 0;      // 0 = stins noaptea, 1..10 = atenuat
  bool     wifiOn    = true;
  bool     bleOn     = true;
  bool     ntpOn     = true;
  String   ssid      = "";
  String   pass      = "";
  String   tz        = "EET-2EEST,M3.5.0/3,M10.5.0/4";   // România cu ora de vară
} cfg;

Preferences prefs;

void loadConfig() {
  prefs.begin("vfd", true);
  cfg.clockSec  = prefs.getUChar("cs", cfg.clockSec);
  cfg.tempSec   = prefs.getUChar("ts", cfg.tempSec);
  cfg.bright    = prefs.getUChar("br", cfg.bright);
  cfg.showDate  = prefs.getBool("dt", cfg.showDate);
  cfg.clkFmt    = prefs.getUChar("fmt", cfg.clkFmt);
  cfg.timeFirst = prefs.getBool("tf", cfg.timeFirst);
  cfg.dispOn    = prefs.getBool("on", cfg.dispOn);
  cfg.statusSym = prefs.getBool("st", cfg.statusSym);
  cfg.tempOff   = prefs.getFloat("to", cfg.tempOff);
  cfg.nightOn   = prefs.getBool("nOn", cfg.nightOn);
  cfg.nightFrom = prefs.getUChar("nFr", cfg.nightFrom);
  cfg.nightTo   = prefs.getUChar("nTo", cfg.nightTo);
  cfg.nightBr   = prefs.getUChar("nBr", cfg.nightBr);
  cfg.wifiOn    = prefs.getBool("wifi", cfg.wifiOn);
  cfg.bleOn     = prefs.getBool("ble", cfg.bleOn);
  cfg.ntpOn     = prefs.getBool("ntp", cfg.ntpOn);
  cfg.ssid      = prefs.getString("ssid", cfg.ssid);
  cfg.pass      = prefs.getString("pass", cfg.pass);
  cfg.tz        = prefs.getString("tz", cfg.tz);
  prefs.end();
  cfg.bright = constrain(cfg.bright, 1, 10);
  cfg.nightBr = constrain(cfg.nightBr, 0, 10);
}

void saveConfig() {
  prefs.begin("vfd", false);
  prefs.putUChar("cs", cfg.clockSec);
  prefs.putUChar("ts", cfg.tempSec);
  prefs.putUChar("br", cfg.bright);
  prefs.putBool("dt", cfg.showDate);
  prefs.putUChar("fmt", cfg.clkFmt);
  prefs.putBool("tf", cfg.timeFirst);
  prefs.putBool("on", cfg.dispOn);
  prefs.putBool("st", cfg.statusSym);
  prefs.putFloat("to", cfg.tempOff);
  prefs.putBool("nOn", cfg.nightOn);
  prefs.putUChar("nFr", cfg.nightFrom);
  prefs.putUChar("nTo", cfg.nightTo);
  prefs.putUChar("nBr", cfg.nightBr);
  prefs.putBool("wifi", cfg.wifiOn);
  prefs.putBool("ble", cfg.bleOn);
  prefs.putBool("ntp", cfg.ntpOn);
  prefs.putString("ssid", cfg.ssid);
  prefs.putString("pass", cfg.pass);
  prefs.putString("tz", cfg.tz);
  prefs.end();
}

// ============================================================ afișaj (multiplexare din timer)
volatile uint16_t frame[NUM_GRIDS];
volatile uint32_t gridWord[NUM_GRIDS];
volatile bool displayBlank = false;
hw_timer_t *timer = nullptr;

static inline void IRAM_ATTR pinHi(int p) { REG_WRITE(GPIO_OUT_W1TS_REG, 1UL << p); }
static inline void IRAM_ATTR pinLo(int p) { REG_WRITE(GPIO_OUT_W1TC_REG, 1UL << p); }

static void IRAM_ATTR shiftWord(uint32_t w) {
  for (int8_t i = 31; i >= 0; i--) {      // bitul 31 -> R3 Q7, bitul 0 -> R0 Q0
    if (w & (1UL << i)) pinHi(PIN_DATA); else pinLo(PIN_DATA);
    pinHi(PIN_CLK);
    pinLo(PIN_CLK);
  }
  pinHi(PIN_LATCH);
  pinLo(PIN_LATCH);
}

static volatile uint8_t isrGrid = 0;
static volatile bool isrPhaseBlank = true;

void IRAM_ATTR onTimer() {
  if (isrPhaseBlank || displayBlank) {
    shiftWord(0);                          // faza de stins între grile (anti-ghosting)
  } else {
    shiftWord(gridWord[isrGrid]);
    isrGrid = (isrGrid + 1) % NUM_GRIDS;
  }
  isrPhaseBlank = !isrPhaseBlank;
}

uint32_t buildWord(uint8_t grid, uint16_t segMask) {
  uint32_t w = 1UL << GRID_CH[grid];
  for (uint8_t s = 0; s < NUM_SEGS; s++)
    if (segMask & (1u << s)) w |= 1UL << SEG_CH[s];
  return w;
}

void commitFrame() {
  for (uint8_t g = 0; g < NUM_GRIDS; g++) gridWord[g] = buildWord(g, frame[g]);
}

// Scrie text pe S1..S14. '.' se atașează cifrei anterioare (punct), ',' virgulă, '\'' apostrof.
void renderText(const char *s, uint16_t g0) {
  for (uint8_t g = 0; g < NUM_GRIDS; g++) frame[g] = 0;
  frame[0] = g0;
  int pos = 0;   // ultima poziție scrisă
  for (const char *p = s; *p; p++) {
    char c = *p;
    if ((c == '.' || c == ',' || c == '\'') && pos >= 1) {
      frame[pos] |= 1u << (c == '.' ? SEG_DP : c == ',' ? SEG_COMMA : SEG_APOS);
      continue;
    }
    if (pos >= 14) break;
    pos++;
    frame[pos] = glyph(c);
  }
  commitFrame();
}

void setBrightness(uint8_t level) {   // 0 = stins, 1..10
  displayBlank = (level == 0);
  // OE activ LOW: duty mare = mai mult timp stins
  uint32_t duty = level >= 10 ? 0 : (uint32_t)(255 - level * 255 / 10);
  ledcWrite(PIN_OE, level == 0 ? 255 : duty);
}

// ============================================================ periferice
RTC_DS3231 rtc;
DHT dht(PIN_DHT, DHT22);
bool rtcOk = false;
bool dhtOk = false;
float tempC = NAN, humid = NAN;
volatile bool ntpSynced = false;
bool ntpWritePending = false;

void applyTimezone() {
  setenv("TZ", cfg.tz.c_str(), 1);
  tzset();
}

void setSystemTime(time_t utc) {
  struct timeval tv = { .tv_sec = utc, .tv_usec = 0 };
  settimeofday(&tv, nullptr);
  if (rtcOk) rtc.adjust(DateTime((uint32_t)utc));
}

void onNtpSync(struct timeval *tv) {
  ntpSynced = true;
  ntpWritePending = true;   // scris în RTC din loop()
}

bool timeValid() { return time(nullptr) > 1700000000; }

// ============================================================ Wi-Fi
WebServer server(80);
String wifiState = "off";   // off / sta / ap / connecting
uint32_t wifiConnectStart = 0;
bool otaRunning = false;
bool webStarted = false;

void startAP() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  wifiState = "ap";
  Serial.printf("WiFi AP %s / %s  IP %s\n", AP_SSID, AP_PASS, WiFi.softAPIP().toString().c_str());
}

void wifiStart() {
  if (!cfg.wifiOn) return;
  WiFi.setHostname(HOSTNAME);
  if (cfg.ssid.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
    wifiState = "connecting";
    wifiConnectStart = millis();
  } else {
    startAP();
  }
}

void wifiStop() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  wifiState = "off";
}

void wifiLoop() {
  if (!cfg.wifiOn) return;
  if (wifiState == "connecting") {
    if (WiFi.status() == WL_CONNECTED) {
      wifiState = "sta";
      Serial.printf("WiFi conectat: %s\n", WiFi.localIP().toString().c_str());
      if (cfg.ntpOn) configTzTime(cfg.tz.c_str(), "pool.ntp.org", "time.google.com");
      MDNS.begin(HOSTNAME);
      MDNS.addService("http", "tcp", 80);
    } else if (millis() - wifiConnectStart > 20000) {
      Serial.println("WiFi: nu se conectează, pornesc AP");
      startAP();
    }
  } else if (wifiState == "sta" && WiFi.status() != WL_CONNECTED) {
    wifiState = "connecting";
    wifiConnectStart = millis();
    WiFi.reconnect();
  }
}

// ============================================================ JSON: stare + comenzi (comun HTTP și BLE)
bool bleClient = false;

String statusJson() {
  JsonDocument d;
  d["ver"] = FW_VERSION;
  time_t now = time(nullptr);
  d["epoch"] = (uint32_t)now;
  if (timeValid()) {
    struct tm lt; localtime_r(&now, &lt);
    char buf[24];
    strftime(buf, sizeof(buf), "%d.%m.%Y %H:%M:%S", &lt);
    d["time"] = buf;
  } else {
    d["time"] = "--";
  }
  if (!isnan(tempC)) d["t"] = roundf(tempC * 10) / 10.0f;
  if (!isnan(humid)) d["h"] = roundf(humid * 10) / 10.0f;
  d["rtc"] = rtcOk;
  d["dht"] = dhtOk;
  d["ntp"] = ntpSynced;
  d["wifi"] = wifiState;
  d["ip"] = wifiState == "sta" ? WiFi.localIP().toString() : (wifiState == "ap" ? WiFi.softAPIP().toString() : "");
  d["ble"] = cfg.bleOn;
  d["bleConn"] = bleClient;
  JsonObject c = d["cfg"].to<JsonObject>();
  c["cs"] = cfg.clockSec;  c["ts"] = cfg.tempSec;  c["br"] = cfg.bright;
  c["dt"] = cfg.showDate;  c["on"] = cfg.dispOn;   c["st"] = cfg.statusSym;
  c["to"] = cfg.tempOff;   c["nOn"] = cfg.nightOn; c["nFr"] = cfg.nightFrom;
  c["nTo"] = cfg.nightTo;  c["nBr"] = cfg.nightBr; c["wifi"] = cfg.wifiOn;
  c["ble"] = cfg.bleOn;    c["ntp"] = cfg.ntpOn;   c["ssid"] = cfg.ssid;
  c["tz"] = cfg.tz;
  c["fmt"] = cfg.clkFmt;   c["tf"] = cfg.timeFirst;
  String out;
  serializeJson(d, out);
  return out;
}

void bleSetEnabled(bool on);   // mai jos
bool pendingRestart = false;
bool pendingWifiRestart = false;

// Comenzi: {"cmd":"get"} | {"cmd":"set", ...câmpuri cfg} | {"cmd":"time","epoch":N}
//          {"cmd":"wifi","ssid":"..","pass":".."} | {"cmd":"restart"} | {"cmd":"ntp"}
String handleCommand(const String &body) {
  JsonDocument in;
  if (deserializeJson(in, body)) return "{\"ok\":false,\"err\":\"json\"}";
  String cmd = in["cmd"] | "get";

  if (cmd == "set") {
    bool wifiChanged = false, bleChanged = false;
    if (in["cs"].is<int>())   cfg.clockSec  = constrain((int)in["cs"], 0, 255);
    if (in["ts"].is<int>())   cfg.tempSec   = constrain((int)in["ts"], 0, 255);
    if (in["br"].is<int>())   cfg.bright    = constrain((int)in["br"], 1, 10);
    if (in["dt"].is<bool>())  cfg.showDate  = in["dt"];
    if (in["fmt"].is<int>())  cfg.clkFmt    = constrain((int)in["fmt"], 0, 1);
    if (in["tf"].is<bool>())  cfg.timeFirst = in["tf"];
    if (in["on"].is<bool>())  cfg.dispOn    = in["on"];
    if (in["st"].is<bool>())  cfg.statusSym = in["st"];
    if (in["to"].is<float>()) cfg.tempOff   = in["to"];
    if (in["nOn"].is<bool>()) cfg.nightOn   = in["nOn"];
    if (in["nFr"].is<int>())  cfg.nightFrom = constrain((int)in["nFr"], 0, 23);
    if (in["nTo"].is<int>())  cfg.nightTo   = constrain((int)in["nTo"], 0, 23);
    if (in["nBr"].is<int>())  cfg.nightBr   = constrain((int)in["nBr"], 0, 10);
    if (in["ntp"].is<bool>()) cfg.ntpOn     = in["ntp"];
    if (in["tz"].is<const char *>()) { cfg.tz = (const char *)in["tz"]; applyTimezone(); }
    if (in["wifi"].is<bool>() && (bool)in["wifi"] != cfg.wifiOn) { cfg.wifiOn = in["wifi"]; wifiChanged = true; }
    if (in["ble"].is<bool>() && (bool)in["ble"] != cfg.bleOn)    { cfg.bleOn = in["ble"]; bleChanged = true; }
    saveConfig();
    if (wifiChanged) pendingWifiRestart = true;
    if (bleChanged) bleSetEnabled(cfg.bleOn);
  } else if (cmd == "time") {
    if (in["epoch"].is<uint32_t>()) setSystemTime((time_t)(uint32_t)in["epoch"]);
  } else if (cmd == "wifi") {
    cfg.ssid = (const char *)(in["ssid"] | "");
    cfg.pass = (const char *)(in["pass"] | "");
    cfg.wifiOn = true;
    saveConfig();
    pendingWifiRestart = true;
  } else if (cmd == "ntp") {
    if (wifiState == "sta") configTzTime(cfg.tz.c_str(), "pool.ntp.org", "time.google.com");
  } else if (cmd == "restart") {
    pendingRestart = true;
  }
  return statusJson();
}

// ============================================================ pagina web + OTA HTTP
const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="ro"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>VFD Ceas</title>
<style>body{font-family:system-ui,sans-serif;background:#0b1120;color:#e2e8f0;max-width:520px;margin:auto;padding:12px}
h1{color:#2dd4bf;font-size:20px}fieldset{border:1px solid #334155;border-radius:8px;margin:10px 0}
label{display:flex;justify-content:space-between;align-items:center;margin:6px 0;gap:8px}
input,select{background:#1e293b;color:#e2e8f0;border:1px solid #334155;border-radius:6px;padding:5px;max-width:200px}
button{background:#0d9488;color:#fff;border:0;border-radius:6px;padding:8px 12px;margin:4px 4px 0 0}
#st{font-family:monospace;background:#1e293b;padding:8px;border-radius:6px;white-space:pre-wrap}</style></head><body>
<h1>VFD Futaba — ceas</h1><div id="st">...</div>
<fieldset><legend>Afișaj</legend>
<label>Ceas (secunde, 0 = nu)<input id="cs" type="number" min="0" max="255"></label>
<label>Temperatură (secunde, 0 = nu)<input id="ts" type="number" min="0" max="255"></label>
<label>Luminozitate 1–10<input id="br" type="range" min="1" max="10"></label>
<label>Data pe ecran<input id="dt" type="checkbox"></label>
<label>Format<select id="fmt"><option value="1">22.46  28.12.2026</option><option value="0">22.46.30  28.12.26</option></select></label>
<label>Ora înaintea datei<input id="tf" type="checkbox"></label>
<label>Display pornit<input id="on" type="checkbox"></label>
<label>Simboluri stare<input id="st2" type="checkbox"></label>
<label>Corecție temperatură °C<input id="to" type="number" step="0.1"></label></fieldset>
<fieldset><legend>Noapte</legend>
<label>Mod noapte<input id="nOn" type="checkbox"></label>
<label>De la ora<input id="nFr" type="number" min="0" max="23"></label>
<label>Până la ora<input id="nTo" type="number" min="0" max="23"></label>
<label>Luminozitate noapte (0 = stins)<input id="nBr" type="number" min="0" max="10"></label></fieldset>
<fieldset><legend>Timp</legend>
<label>Sincronizare NTP<input id="ntp" type="checkbox"></label>
<label>Fus orar (POSIX)<input id="tz"></label>
<button onclick="syncTime()">Ora de pe telefon/PC</button></fieldset>
<button onclick="save()">Salvează</button>
<fieldset><legend>Wi-Fi</legend>
<label>Rețea<input id="ssid"></label><label>Parolă<input id="pass" type="password"></label>
<button onclick="wifi()">Conectează</button></fieldset>
<fieldset><legend>Actualizare firmware (OTA)</legend>
<form method="POST" action="/update" enctype="multipart/form-data"><input type="file" name="firmware" accept=".bin">
<button>Încarcă</button></form></fieldset>
<script>
const $=i=>document.getElementById(i);
async function api(o){const r=await fetch('/api',{method:'POST',body:JSON.stringify(o)});return r.json();}
function show(s){$('st').textContent=`${s.time}\nTemp: ${s.t??'--'}°C  Umid: ${s.h??'--'}%\nWi-Fi: ${s.wifi} ${s.ip}  BLE: ${s.ble?'da':'nu'}  v${s.ver}`;}
async function load(){const s=await api({cmd:'get'});show(s);const c=s.cfg;
for(const k of['cs','ts','br','to','nFr','nTo','nBr','tz','ssid','fmt'])$(k).value=c[k];
for(const k of['dt','on','nOn','ntp','tf'])$(k).checked=c[k];$('st2').checked=c.st;}
async function save(){show(await api({cmd:'set',cs:+$('cs').value,ts:+$('ts').value,br:+$('br').value,dt:$('dt').checked,fmt:+$('fmt').value,tf:$('tf').checked,
on:$('on').checked,st:$('st2').checked,to:+$('to').value,nOn:$('nOn').checked,nFr:+$('nFr').value,nTo:+$('nTo').value,
nBr:+$('nBr').value,ntp:$('ntp').checked,tz:$('tz').value}));}
async function syncTime(){show(await api({cmd:'time',epoch:Math.floor(Date.now()/1000)}));}
async function wifi(){await api({cmd:'wifi',ssid:$('ssid').value,pass:$('pass').value});alert('Se reconectează...');}
load();setInterval(async()=>show(await api({cmd:'get'})),2000);
</script></body></html>)HTML";

void stopDisplayForOta() {
  otaRunning = true;
  timerStop(timer);
  shiftWord(0);
}

void setupWeb() {
  if (webStarted) return;
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api", HTTP_GET, []() { server.send(200, "application/json", statusJson()); });
  server.on("/api", HTTP_POST, []() { server.send(200, "application/json", handleCommand(server.arg("plain"))); });
  server.on("/update", HTTP_POST,
    []() {
      bool ok = !Update.hasError();
      server.send(ok ? 200 : 500, "text/plain", ok ? "OK - repornire" : "EROARE OTA");
      delay(500);
      ESP.restart();
    },
    []() {
      HTTPUpload &up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        stopDisplayForOta();
        Serial.printf("OTA: %s\n", up.filename.c_str());
        Update.begin(UPDATE_SIZE_UNKNOWN);
      } else if (up.status == UPLOAD_FILE_WRITE) {
        Update.write(up.buf, up.currentSize);
      } else if (up.status == UPLOAD_FILE_END) {
        Update.end(true);
        Serial.printf("OTA: %u octeți\n", up.totalSize);
      }
    });
  server.begin();

  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.onStart([]() { stopDisplayForOta(); });
  ArduinoOTA.begin();
  webStarted = true;
}

// ============================================================ Bluetooth LE
BLEServer *bleServer = nullptr;
BLECharacteristic *bleStatus = nullptr;
bool bleInited = false;
String blePendingCmd;
volatile bool bleCmdReady = false;

class SrvCB : public BLEServerCallbacks {
  void onConnect(BLEServer *s) override { bleClient = true; }
  void onDisconnect(BLEServer *s) override {
    bleClient = false;
    if (cfg.bleOn) BLEDevice::startAdvertising();
  }
};

class CmdCB : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    auto raw = c->getValue();
    blePendingCmd = String(raw.c_str());
    bleCmdReady = true;          // procesat în loop(), nu în callback-ul BLE
  }
};

void bleNotifyStatus() {
  if (!bleInited || !bleStatus) return;
  String s = statusJson();
  bleStatus->setValue((uint8_t *)s.c_str(), s.length());
  if (bleClient) bleStatus->notify();
}

void bleInit() {
  BLEDevice::init("VFD-Ceas");
  BLEDevice::setMTU(517);
  bleServer = BLEDevice::createServer();
  bleServer->setCallbacks(new SrvCB());
  BLEService *svc = bleServer->createService(BLE_SVC_UUID);
  BLECharacteristic *cmd = svc->createCharacteristic(BLE_CMD_UUID,
      BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  cmd->setCallbacks(new CmdCB());
  bleStatus = svc->createCharacteristic(BLE_STATUS_UUID,
      BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  bleStatus->addDescriptor(new BLE2902());
  svc->start();
  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(BLE_SVC_UUID);
  adv->setScanResponse(true);
  bleInited = true;
}

void bleSetEnabled(bool on) {
  if (on) {
    if (!bleInited) bleInit();
    BLEDevice::startAdvertising();
  } else if (bleInited) {
    BLEDevice::stopAdvertising();
    if (bleClient && bleServer) bleServer->disconnect(bleServer->getConnId());
  }
}

// ============================================================ butoane
struct Button {
  int pin; bool last; uint32_t downAt; bool longDone;
};
Button btns[3] = {{PIN_BTN_WIFI, true, 0, false}, {PIN_BTN_BT, true, 0, false}, {PIN_BTN_DISP, true, 0, false}};

void onShortPress(int idx) {
  if (idx == 0) {
    cfg.wifiOn = !cfg.wifiOn;
    pendingWifiRestart = true;
  } else if (idx == 1) {
    cfg.bleOn = !cfg.bleOn;
    bleSetEnabled(cfg.bleOn);
  } else {
    cfg.dispOn = !cfg.dispOn;
  }
  saveConfig();
}

void onLongPress(int idx) {
  if (idx == 0) {               // BTN1 ținut 5 s: uită rețeaua, mod AP
    cfg.ssid = ""; cfg.pass = ""; cfg.wifiOn = true;
    saveConfig();
    pendingWifiRestart = true;
  }
}

void buttonsLoop() {
  static uint32_t lastScan = 0;
  if (millis() - lastScan < 20) return;   // debounce 20 ms
  lastScan = millis();
  for (int i = 0; i < 3; i++) {
    bool up = digitalRead(btns[i].pin);
    if (!up && btns[i].last) { btns[i].downAt = millis(); btns[i].longDone = false; }
    if (!up && !btns[i].longDone && millis() - btns[i].downAt > 5000) { btns[i].longDone = true; onLongPress(i); }
    if (up && !btns[i].last && !btns[i].longDone && millis() - btns[i].downAt > 40) onShortPress(i);
    btns[i].last = up;
  }
}

// ============================================================ conținut afișaj
uint8_t page = 0;           // 0 = ceas, 1 = temperatură
uint32_t pageSince = 0;

bool inNight(int hour) {
  if (!cfg.nightOn) return false;
  if (cfg.nightFrom == cfg.nightTo) return false;
  if (cfg.nightFrom < cfg.nightTo) return hour >= cfg.nightFrom && hour < cfg.nightTo;
  return hour >= cfg.nightFrom || hour < cfg.nightTo;   // trece peste miezul nopții
}

void updateDisplay() {
  time_t now = time(nullptr);
  struct tm lt; localtime_r(&now, &lt);

  // luminozitate
  uint8_t level = cfg.dispOn ? cfg.bright : 0;
  if (cfg.dispOn && timeValid() && inNight(lt.tm_hour)) level = cfg.nightBr;
  setBrightness(level);

  // alegerea paginii
  bool canTemp = dhtOk && cfg.tempSec > 0;
  bool canClock = cfg.clockSec > 0 || !canTemp;
  uint32_t dur = (page == 0 ? cfg.clockSec : cfg.tempSec) * 1000UL;
  if (page == 1 && !canTemp) { page = 0; pageSince = millis(); }
  else if (page == 0 && !canClock && canTemp) { page = 1; pageSince = millis(); }
  else if (canTemp && canClock && millis() - pageSince >= dur) { page ^= 1; pageSince = millis(); }

  uint16_t g0 = 0;
  if (cfg.statusSym) {
    if (wifiState == "sta") g0 |= G0_WIFI;
    if (bleClient) g0 |= G0_BLE;
    if (!rtcOk || (cfg.tempSec > 0 && !dhtOk)) g0 |= G0_ERR;
  }

  char buf[40];
  if (page == 1) {
    snprintf(buf, sizeof(buf), "%5.1f*C %5.1frH", tempC, humid);           // " 23.4°C  48.5rH"
  } else {
    char tb[12], db[16];
    if (!timeValid()) {
      strcpy(tb, cfg.clkFmt ? "--.--" : "--.--.--");
      strcpy(db, cfg.clkFmt ? "--.--.----" : "--.--.--");
    } else if (cfg.clkFmt == 1) {   // fără secunde, an pe 4 cifre
      snprintf(tb, sizeof(tb), "%02d.%02d", lt.tm_hour, lt.tm_min);
      snprintf(db, sizeof(db), "%02d.%02d.%04d", lt.tm_mday, lt.tm_mon + 1, lt.tm_year + 1900);
    } else {                        // cu secunde, an pe 2 cifre
      snprintf(tb, sizeof(tb), "%02d.%02d.%02d", lt.tm_hour, lt.tm_min, lt.tm_sec);
      snprintf(db, sizeof(db), "%02d.%02d.%02d", lt.tm_mday, lt.tm_mon + 1, lt.tm_year % 100);
    }
    if (!cfg.showDate)        snprintf(buf, sizeof(buf), "%s%s", cfg.clkFmt ? "     " : "    ", tb);
    else if (cfg.timeFirst)   snprintf(buf, sizeof(buf), "%s  %s", tb, db);
    else                      snprintf(buf, sizeof(buf), "%s  %s", db, tb);
  }
  renderText(buf, g0);
}

void readDht() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (isnan(t) || isnan(h)) { dhtOk = false; return; }
  tempC = t + cfg.tempOff;
  humid = h;
  dhtOk = true;
}

// ============================================================ test segmente
void runTestMode() {
  for (uint8_t s = 0; s < NUM_SEGS; s++) {
    for (uint8_t g = 0; g < NUM_GRIDS; g++) frame[g] = 1u << s;
    commitFrame();
    Serial.printf("Segment %-8s  canal %2u  pin VFD %2u\n", SEG_NAME[s], SEG_CH[s], SEG_VFD_PIN[s]);
    delay(2500);
  }
  for (uint8_t d = 0; d < 10; d++) {
    char b[16]; memset(b, '0' + d, 14); b[14] = 0;
    renderText(b, 0);
    Serial.printf("Cifra %u\n", d);
    delay(1500);
  }
}

// ============================================================ setup / loop
void setup() {
  Serial.begin(115200);
  Serial.printf("\nVFD Ceas v%s\n", FW_VERSION);

  // OE sus (stins) cât mai devreme; pe placă există și pull-up 10k
  pinMode(PIN_OE, OUTPUT);
  digitalWrite(PIN_OE, HIGH);

  pinMode(PIN_DATA, OUTPUT);
  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_LATCH, OUTPUT);
  pinLo(PIN_CLK); pinLo(PIN_LATCH);
  shiftWord(0);

  for (auto &b : btns) pinMode(b.pin, INPUT_PULLUP);

  loadConfig();
  applyTimezone();

  ledcAttach(PIN_OE, 25000, 8);
  renderText("-------------", 0);
  setBrightness(cfg.bright);

  timer = timerBegin(1000000);
  timerAttachInterrupt(timer, &onTimer);
  timerAlarm(timer, 1000000UL / (2UL * NUM_GRIDS * 100UL), true, 0);   // ~100 Hz pe cadru

  Wire.begin(21, 22);
  rtcOk = rtc.begin();
  if (rtcOk && !rtc.lostPower()) {
    struct timeval tv = { .tv_sec = (time_t)rtc.now().unixtime(), .tv_usec = 0 };
    settimeofday(&tv, nullptr);
  }
  Serial.println(rtcOk ? "RTC OK" : "RTC lipsă");

  dht.begin();
  sntp_set_time_sync_notification_cb(onNtpSync);

  wifiStart();
  setupWeb();
  if (cfg.bleOn) bleSetEnabled(true);
  pageSince = millis();
}

void loop() {
#if TEST_MODE
  runTestMode();
  return;
#endif
  if (otaRunning) { ArduinoOTA.handle(); server.handleClient(); return; }

  server.handleClient();
  ArduinoOTA.handle();
  wifiLoop();
  buttonsLoop();

  if (bleCmdReady) {
    bleCmdReady = false;
    handleCommand(blePendingCmd);
    bleNotifyStatus();
  }

  if (pendingWifiRestart) {
    pendingWifiRestart = false;
    wifiStop();
    delay(100);
    wifiStart();
  }
  if (pendingRestart) { delay(300); ESP.restart(); }

  if (ntpWritePending) {
    ntpWritePending = false;
    if (rtcOk) rtc.adjust(DateTime((uint32_t)time(nullptr)));
    Serial.println("NTP -> RTC");
  }

  static uint32_t lastDht = 0;
  if (millis() - lastDht > 5000 || lastDht == 0) { lastDht = millis(); readDht(); }

  static uint32_t lastDisp = 0;
  if (millis() - lastDisp > 200) { lastDisp = millis(); updateDisplay(); }

  static uint32_t lastNotify = 0;
  if (bleClient && millis() - lastNotify > 1000) { lastNotify = millis(); bleNotifyStatus(); }
}
