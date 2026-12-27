# VFD tub ceas — Futaba 15-MT-35G cu ESP32

Ceas cu dată, oră, temperatură și umiditate pe un display VFD **Futaba 15-MT-35G** (14 cifre + o poziție de simboluri),
recuperat dintr-un calculator de birou cu imprimantă (procesor original **M34203M4-131SP**).

Placa originală rămâne **doar ca sursă de alimentare** (transformator → filament + linia de −28V).
Comanda display-ului o preiau:

```
ESP32 DevKit V4 ──► 3× 74HC595D ──► 3× TD62783AD ──► 15 grile + 8 anozi VFD
      │  (3.3V logică)                (comută ~28V)
      ├── I2C ── RTC DS3231 (ZS-042)
      ├── DHT22 (temperatură + umiditate)
      ├── 3 butoane (Wi-Fi / Bluetooth / display)
      └── Wi-Fi + Bluetooth ── aplicația Android (setări, oră, OTA)
```

## Tubul VFD

| Placa originală cu tubul | Futaba 15-MT-35G | Test cu 0V pe pini + mapare |
|---|---|---|
| [![Placa originală](docs/images/01_placa_originala.jpg)](docs/images/01_placa_originala.jpg) | [![Display Futaba](docs/images/02_display_futaba_15-MT-35G.jpg)](docs/images/02_display_futaba_15-MT-35G.jpg) | [![Mapare pini](docs/images/03_mapare_pini_test.jpg)](docs/images/03_mapare_pini_test.jpg) |

| Notițe anozi / segmente | ESP32 DevKit V4 + RTC DS3231 |
|---|---|
| [![Notițe anozi](docs/images/04_notite_anozi.jpg)](docs/images/04_notite_anozi.jpg) | [![ESP32 și RTC](docs/images/06_esp32_rtc.jpg)](docs/images/06_esp32_rtc.jpg) |

## 🔧 Progres montaj (în lucru)

**Decembrie 2026:**

- Piesele de la TME au sosit.
- Cele 6 cipuri sunt lipite pe două plăci MS-DIP/SMD1, montate etaj cu distanțiere:
  - jos, placa logică cu 3× 74HC595D;
  - sus, placa de putere cu 3× TD62783AD.
- Legăturile dintre cele două plăci (Q0–Q7 → IN1–IN8, alimentare, masă, cascadare) sunt făcute.

| Plăcile etajate | Driverele TD62783AD (sus) | Legăturile pe spate |
|---|---|---|
| [![Cele două plăci](docs/images/montaj/08_montaj_cele_doua_placi.jpg)](docs/images/montaj/08_montaj_cele_doua_placi.jpg) | [![Drivere TD62783AD](docs/images/montaj/09_montaj_drivere_TD62783AD.jpg)](docs/images/montaj/09_montaj_drivere_TD62783AD.jpg) | [![Legături](docs/images/montaj/07_montaj_legaturi_spate.jpg)](docs/images/montaj/07_montaj_legaturi_spate.jpg) |

### Ce mai e de făcut

**Pe plăcile cu cipuri**

- [ ] **23 de rezistențe pull-down de 47–100 kΩ**, câte una de la fiecare ieșire TD62783AD folosită spre GND. Fără ele, segmentele licăresc.
- [ ] **Condensatori de decuplare:**
  - 100 nF lângă pinul 16 al fiecărui 74HC595D;
  - 100 nF + 10 µF/50V lângă pinii 9/10 ai fiecărui TD62783AD.
- [ ] **Pull-up de 10 kΩ** de la OE (pinul 13 al registrelor) la 3,3V. Ține display-ul stins cât pornește ESP32.
- [ ] Verificare cu multimetrul: niciun scurt între +28V, 3,3V și GND. Pinii 9 și 10 ai lui TD62783AD nu sunt inversați.

**Placa originală**

- [ ] Procesorul M34203M4 scos sau izolat.
- [ ] Pinii 2–25 ai tubului deconectați de pe placa veche. Rămân doar 1 și 27, la filament.
- [ ] Test de sarcină pe linia de −28V: ~60 mA, cu o rezistență de 470 Ω / 2 W. Trebuie să rămână peste ~24V.

**Cablaj**

- [ ] 23 de fire de la ieșirile TD62783AD la pinii tubului, după tabelul din [HARDWARE.md §3](docs/HARDWARE.md#alocarea-canalelor).
- [ ] ESP32 ↔ 74HC595D: GPIO 25, 26, 27, 14, plus 3,3V și GND.
- [ ] RTC DS3231 (GPIO 21/22), DHT22 (GPIO 4 + 10 kΩ la 3,3V), cele 3 butoane (GPIO 32/33/19 → GND).
- [ ] Alimentare:
  - −28V placă → GND nou;
  - 0V placă → +28V (pinul 9 al lui TD62783AD și intrarea DFR0379);
  - DFR0379 reglat la 5,0V → pinul 5V al ESP32.

**Pornire și software**

- [ ] Prima scriere a firmware-ului cu `TEST_MODE 1`. Se verifică ordinea segmentelor a–g (pinii 7/8/9).
- [ ] Firmware normal, aplicația Android, setarea rețelei Wi-Fi.
- [ ] Opțional: carcasă printată 3D.

## Schema electrică

[![Schema electrică](docs/schema/schema_electrica.svg)](docs/schema/schema_electrica.svg)

🔍 [Versiunea interactivă](https://htmlpreview.github.io/?https://github.com/sensoriulian/vfd-tub-ceas/blob/main/docs/schema/schema_electrica.html): zoom, inspector, tabel pin-la-pin.
Schema v2.0: ESP32, RTC, DHT22, 3 butoane, OE pe GPIO 14.
⚠️ Vezi [diferențele față de HARDWARE.md](docs/schema/README.md#️-diferențe-față-de-hardwaremd) înainte de lipire.

## Descărcări

📦 **[Releases → latest](https://github.com/sensoriulian/vfd-tub-ceas/releases/tag/latest)**:

- `VFD-Ceas.apk` — aplicația Android;
- `vfd_clock_full_0x0.bin` — prima scriere prin USB;
- `vfd_clock_ota.bin` — actualizare OTA.

Toate se construiesc automat cu GitHub Actions.

## Status

| Etapă | Stare |
|---|---|
| Reverse-engineering pini display | ✅ făcut (vezi [docs/HARDWARE.md](docs/HARDWARE.md)) |
| Identificare tensiuni (filament AC, −28V) | ✅ făcut |
| Test manual: 0V pe grilă + anod aprinde segmentul | ✅ confirmat |
| Comandă piese TME | ✅ sosite |
| Montaj plăci logică + putere (6 cipuri + legături între ele) | ✅ făcut |
| Pull-down-uri, decuplare, cablaj spre tub / ESP32 | ⏳ în lucru (vezi [Ce mai e de făcut](#ce-mai-e-de-făcut)) |
| Firmware ESP32 v2.0 (DHT22, butoane, Wi-Fi, BLE, OTA) | 🧪 în [firmware/vfd_clock](firmware/vfd_clock) — netestat pe hardware |
| Aplicație Android (BLE + Wi-Fi, setări, OTA) | 🧪 în [android/](android) |
| Verificare mapare segmente a–g | ⬜ cu `TEST_MODE` din firmware |

## Structura repo

| Cale | Conținut |
|---|---|
| [docs/HARDWARE.md](docs/HARDWARE.md) | Maparea pinilor, alimentare, schema de conectare, BOM, verificări înainte de pornire |
| [docs/schema/](docs/schema) | Schema electrică interactivă (HTML/SVG), cu notele de diferență față de HARDWARE.md |
| [android/](android) | Aplicația Android (Kotlin / Compose) |
| [firmware/vfd_clock/](firmware/vfd_clock) | Sketch Arduino pentru ESP32 (multiplexare 15 grile, RTC, sincronizare NTP opțională) |
| [docs/images/](docs/images) | Poze: placa originală, display, maparea pinilor, ESP32 + RTC, [montaj](docs/images/montaj) |
| [docs/gemini/](docs/gemini) | Documentația și discuția inițială făcute cu Gemini (arhivă) |

## ⚠️ Corecturi față de documentația Gemini

Documentația din `docs/gemini/` are trei probleme care ar împiedica funcționarea:

1. **Numărul de canale.** Display-ul are 15 grile + 10 anozi = 25 de linii, iar 3 perechi dau 24.
   Pentru ceas nu sunt necesare **virgula (pin 26) și apostroful (pin 10)**, deci rămân **23 de linii** și
   **3 perechi sunt suficiente**. Cei doi pini rămân neconectați. Firmware-ul merge neschimbat: biții lor
   ies din lanț, fără efect. A 4-a pereche e necesară doar dacă vrei și virgula/apostroful.
2. **Lipsesc rezistențele pull-down.** TD62783 doar „trage sus” (source driver). Fără o rezistență
   de 47–100 kΩ de la fiecare ieșire spre nivelul „stins”, segmentele rămân în aer și licăresc (ghosting).
3. **Referința de masă.** Filamentul stă la ~−25…−28V față de masa plăcii originale. Dacă GND-ul
   ESP32 = masa plăcii și se folosește un step-up la +28V (cum propune Gemini), filamentul e pe
   referința greșită și nu se aprinde nimic. Soluția din [docs/HARDWARE.md](docs/HARDWARE.md#2-alimentare-și-referința-de-masă):
   **linia de −28V a plăcii devine GND-ul noului circuit**, iar **0V-ul plăcii devine +28V**.
