# Aplicația Android „VFD Ceas”

APK-ul se descarcă de la [Releases → latest](https://github.com/sensoriulian/vfd-tub-ceas/releases/tag/latest) (`VFD-Ceas.apk`).
Îl construiește automat GitHub Actions, la fiecare modificare în `android/` sau `firmware/`.

## Ce face

- **Se conectează prin Bluetooth LE** (caută ceasul automat) **sau prin Wi-Fi**:
  - `192.168.4.1` când ceasul e în mod punct de acces;
  - IP-ul lui când e conectat la router.
- **Afișează starea:** ora, data, temperatura, umiditatea, Wi-Fi, Bluetooth, RTC, DHT22 și versiunea firmware.
- **Setări:**
  - cât timp stă ceasul pe ecran și cât timp stă temperatura;
  - formatul ceasului: `22.46  28.12.2026` sau `22.46.30  28.12.26`, și ordinea (ora sau data întâi), cu previzualizare;
  - luminozitatea;
  - display on/off, data pe ecran, simbolurile de stare;
  - corecția de temperatură;
  - modul de noapte: interval orar și luminozitate;
  - Wi-Fi și Bluetooth pornite/oprite pe ceas;
  - NTP și fusul orar.
- **Setează ora** de pe telefon sau cere sincronizare NTP.
- **Trimite ceasului rețeaua Wi-Fi** de acasă.
- **OTA:** alegi `vfd_clock_ota.bin` și îl trimite ceasului prin Wi-Fi, cu bară de progres.

## Compilare locală

Ai nevoie de Android Studio sau de Gradle 8.9 cu JDK 17 și Android SDK 34:

```
gradle -p android assembleDebug
```
