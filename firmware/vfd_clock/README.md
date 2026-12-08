# Firmware ESP32

> ⚠️ Prima versiune, **necompilată și netestată pe hardware**.

## Ce face

- Multiplexează 15 grile la ~100 Hz dintr-o întrerupere de timer, cu o fază de „stins” între grile (anti-ghosting).
- Citește ora din DS3231 și afișează `DD.MM.YY  HH.MM.SS` pe S1–S14.
- Opțional: dacă completezi `WIFI_SSID` / `WIFI_PASS`, sincronizează RTC-ul din NTP la pornire (ora României, cu ora de vară).

## Compilare (Arduino IDE)

1. Board Manager → instalează **esp32 by Espressif**, versiunea **3.x**.
2. Library Manager → instalează **RTClib** (Adafruit).
3. Placa: **ESP32 Dev Module**.
4. Deschide `vfd_clock.ino` și apasă Upload.

## Primul test

1. Setează `#define TEST_MODE 1` și urcă firmware-ul.
2. Deschide Serial Monitor la 115200.
3. Fiecare anod se aprinde pe rând pe toate cifrele, iar pe Serial apare ce segment ar trebui să fie.
4. Dacă ce vezi nu corespunde cu ce scrie, schimbă ordinea în `SEG_CH[]`. Nu e nevoie să muți fire.
5. Pune înapoi `TEST_MODE 0`.
