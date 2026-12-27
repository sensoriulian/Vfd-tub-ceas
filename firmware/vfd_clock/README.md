# Firmware ESP32 — v2.1

Firmware-ul compilat se descarcă de la [Releases → latest](https://github.com/sensoriulian/vfd-tub-ceas/releases/tag/latest). Îl construiește automat GitHub Actions.

| Fișier | Când îl folosești |
|---|---|
| `vfd_clock_full_0x0.bin` | **prima scriere**, prin USB, la adresa `0x0`. Merge cu ESP Flash Download Tool, cu [web.esphome.io](https://web.esphome.io) sau cu `esptool.py write_flash 0x0 vfd_clock_full_0x0.bin`. |
| `vfd_clock_ota.bin` | actualizări fără fir, din aplicație sau din pagina web a ceasului |

## Funcții

- **Afișaj alternativ:** ceas și dată, apoi temperatură și umiditate (` 23.4°C  48.5rH`).
- **Formatul ceasului** se alege din aplicație sau din pagina web:

  | Format | Exemplu |
  |---|---|
  | fără secunde, anul întreg (implicit) | `22.46  28.12.2026` |
  | cu secunde, anul pe 2 cifre | `22.46.30  28.12.26` |

  Ordinea e tot o setare: ora întâi (implicit) sau data întâi.
  Durata fiecărei pagini se setează din aplicație; 0 = pagina nu mai apare.
- **Luminozitate 1–10:** PWM pe OE (GPIO 14).
- **Mod noapte:** display stins sau atenuat între două ore.
- **Butoane:**

  | Buton | Apăsare scurtă | Ținut 5 s |
  |---|---|---|
  | BTN1 (GPIO 32) | Wi-Fi on/off | șterge rețeaua salvată |
  | BTN2 (GPIO 33) | Bluetooth on/off | — |
  | BTN3 (GPIO 19) | display on/off | — |
- **Wi-Fi:**
  - Dacă are o rețea salvată, se conectează la router și sincronizează ora prin NTP.
  - Dacă nu are rețea salvată, sau nu se poate conecta în 20 s, pornește propria rețea `VFD-Ceas` (parola `vfdceas1`). Ceasul e atunci la `192.168.4.1`.
  - Pagina de setări se deschide în browser, la adresa ceasului.
- **Bluetooth LE:** aceleași comenzi ca pe Wi-Fi, pentru aplicația Android.
- **OTA:** din aplicație, din pagina web (`/update`) sau din Arduino IDE (ArduinoOTA, `vfd-ceas`).
- **Simboluri de stare** în poziția din stânga:

  | Simbol | Înseamnă |
  |---|---|
  | `I` | Wi-Fi conectat |
  | `II` | telefon conectat pe Bluetooth |
  | `E` | RTC sau DHT22 nu răspunde |
- **Setările** rămân salvate în memoria ESP32 (NVS) și după actualizare.

## Compilare manuală (Arduino IDE)

1. esp32 by Espressif **3.1.x** (nu 4.x — biblioteca BLE s-a schimbat).
2. Bibliotecile: **RTClib**, **DHT sensor library**, **Adafruit Unified Sensor**, **ArduinoJson** (7.x).
3. Placa: **ESP32 Dev Module**.
4. **Partition Scheme: „Minimal SPIFFS (1.9MB APP with OTA)”** — obligatoriu. Bluetooth + Wi-Fi + OTA nu încap în partiția implicită.

## API (JSON, identic pe HTTP `POST /api` și pe Bluetooth)

| Comandă | Ce face |
|---|---|
| `{"cmd":"get"}` | starea curentă |
| `{"cmd":"set","cs":10,"ts":5,"br":8,"dt":true,"on":true,"st":true,"to":-0.5,"nOn":true,"nFr":23,"nTo":7,"nBr":0,"ntp":true,"tz":"EET-2EEST,M3.5.0/3,M10.5.0/4","wifi":true,"ble":true,"fmt":1,"tf":true}` | setări (orice subset). `fmt`: 1 = fără secunde, an pe 4 cifre; 0 = cu secunde, an pe 2 cifre. `tf`: ora înaintea datei |
| `{"cmd":"time","epoch":1767000000}` | setează ora (UTC epoch) în ESP32 și RTC |
| `{"cmd":"wifi","ssid":"...","pass":"..."}` | salvează rețeaua și se conectează |
| `{"cmd":"ntp"}` | cere sincronizare NTP acum |
| `{"cmd":"restart"}` | repornește |

Bluetooth: serviciul `6e7a0001-5c2d-4f3a-9b6e-56464443ea01`.

- Comenzile se scriu pe caracteristica `…0002…`.
- Starea vine pe `…0003…`, prin read și notify.

## Primul test al segmentelor

1. Setează `#define TEST_MODE 1` și urcă firmware-ul.
2. Deschide Serial Monitor la 115200.
3. Fiecare anod se aprinde pe rând, iar pe Serial apare ce segment ar trebui să fie.
4. Dacă ordinea diferă, corectează `SEG_CH[]`.
