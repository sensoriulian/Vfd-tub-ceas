# VFD tub ceas — Futaba 15-MT-35G cu ESP32

Ceas cu dată, oră, temperatură și umiditate pe un display VFD **Futaba 15-MT-35G** (14 cifre + o poziție de simboluri),
recuperat dintr-un calculator de birou cu imprimantă (procesor original **M34203M4-131SP**).

Din placa originală a rămas **doar transformatorul pentru filament** (pinii 1 și 27); restul a fost eliminat. Tensiunea de ~30V pentru grile și anozi vine de la o sursă separată.
Comanda display-ului o preiau:

```
ESP32 DevKit V4 ──► 3× 74HC595D ──► 3× TD62783AD ──► 15 grile + 8 anozi VFD
      │  (3.3V logică)                (comută ~28V)
      ├── I2C ── RTC DS3231 (ZS-042)
      ├── DHT22 (temperatură + umiditate)
      ├── 3 butoane (Wi-Fi / Bluetooth / display)
      └── Wi-Fi + Bluetooth ── aplicația Android (setări, oră, OTA)
```

## Cum va arăta

Previzualizare făcută pe o poză reală a tubului: segmentele de fosfor ale tubului sunt „aprinse” digital, cu exact aranjamentul din firmware.

**Pagina de ceas:** 4 variante, alese din aplicație sau din pagina web a ceasului.

| # | Format | Pe ecran |
|---|---|---|
| 1 | ora, apoi data; fără secunde, anul întreg (implicit) | `22.46  28.12.2026` |
| 2 | data, apoi ora; fără secunde, anul întreg | `28.12.2026  22.46` |
| 3 | ora, apoi data; cu secunde, anul pe 2 cifre | `22.46.30  28.12.26` |
| 4 | data, apoi ora; cu secunde, anul pe 2 cifre | `28.12.26  22.46.30` |

**1. Ora, apoi data — fără secunde, anul întreg**
![Varianta 1](docs/images/previzualizare/ceas_1_ora_data_fara_secunde.jpg)

**2. Data, apoi ora — fără secunde, anul întreg**
![Varianta 2](docs/images/previzualizare/ceas_2_data_ora_fara_secunde.jpg)

**3. Ora, apoi data — cu secunde, anul pe 2 cifre**
![Varianta 3](docs/images/previzualizare/ceas_3_ora_data_cu_secunde.jpg)

**4. Data, apoi ora — cu secunde, anul pe 2 cifre**
![Varianta 4](docs/images/previzualizare/ceas_4_data_ora_cu_secunde.jpg)

**Pagina de temperatură:** temperatura și umiditatea de la DHT22

![Ceas: temperatură și umiditate](docs/images/previzualizare/ceas_temp_umid.jpg)

Paginile alternează automat. Din aplicație sau din pagina web a ceasului se setează:

- durata fiecărei pagini;
- formatul ceasului: cu sau fără secunde, anul pe 2 sau 4 cifre;
- ordinea: ora sau data întâi.

## Aplicația Android

Se conectează la ceas prin **Bluetooth** sau **Wi-Fi** și îl configurează complet:

- formatul ceasului și durata paginilor;
- luminozitatea și modul de noapte;
- Wi-Fi, Bluetooth, NTP;
- ora de pe telefon;
- actualizarea firmware-ului (OTA).

APK-ul e în [Releases → latest](https://github.com/sensoriulian/vfd-tub-ceas/releases/latest).

| Conectare | Stare + afișaj | Setări + OTA |
|---|---|---|
| [![Conectare](docs/images/aplicatie/app_1_conectare.png)](docs/images/aplicatie/app_1_conectare.png) | [![Stare și afișaj](docs/images/aplicatie/app_2_stare_afisaj.png)](docs/images/aplicatie/app_2_stare_afisaj.png) | [![Setări și OTA](docs/images/aplicatie/app_3_setari_ota.png)](docs/images/aplicatie/app_3_setari_ota.png) |

> Previzualizare refăcută după codul aplicației (aceleași texte, ordine și culori), cu valori de exemplu.
> Capturile reale din telefon vor fi adăugate după instalare.

## Tubul VFD

**~20 octombrie 2026 — începutul proiectului:**

- Am eliminat tot de pe placa originală. Au rămas doar tubul (lampa) și transformatorul pentru filament.
- Am mapat pinii tubului: 0V aplicat pe grilă + anod aprinde segmentul.

| Placa originală cu tubul | Futaba 15-MT-35G | Test cu 0V pe pini + mapare |
|---|---|---|
| [![Placa originală](docs/images/01_placa_originala.jpg)](docs/images/01_placa_originala.jpg) | [![Display Futaba](docs/images/02_display_futaba_15-MT-35G.jpg)](docs/images/02_display_futaba_15-MT-35G.jpg) | [![Mapare pini](docs/images/03_mapare_pini_test.jpg)](docs/images/03_mapare_pini_test.jpg) |

| Notițe anozi / segmente | ESP32 DevKit V4 + RTC DS3231 |
|---|---|
| [![Notițe anozi](docs/images/04_notite_anozi.jpg)](docs/images/04_notite_anozi.jpg) | [![ESP32 și RTC](docs/images/06_esp32_rtc.jpg)](docs/images/06_esp32_rtc.jpg) |

## 🔧 Progres montaj (în lucru)

| Când | Ce |
|---|---|
| ~20 octombrie 2026 | Început: placa originală golită (au rămas tubul și transformatorul), maparea pinilor (poze mai sus) |
| 14 decembrie 2026 | Comanda plasată la TME |
| 21 decembrie 2026 | Piesele au sosit, livrate din Polonia |
| 26 decembrie 2026 | Cele 6 cipuri lipite, legăturile dintre plăci făcute (poze mai jos) |
| urmează | Cablajul spre tub, ESP32 și periferice, apoi primul test |

**Decembrie 2026:**

- Piesele de la TME (comandate pe 14.12, livrate din Polonia) au sosit pe 21.12. Cipurile au fost montate pe 26.12.
- Cele 6 cipuri sunt lipite pe două plăci MS-DIP/SMD1, montate etaj cu distanțiere:
  - jos, placa logică cu 3× 74HC595D;
  - sus, placa de putere cu 3× TD62783AD.
- Legăturile dintre cele două plăci (Q0–Q7 → IN1–IN8, alimentare, masă, cascadare) sunt făcute.

| Plăcile etajate | Driverele TD62783AD (sus) | Legăturile pe spate |
|---|---|---|
| [![Cele două plăci](docs/images/montaj/08_montaj_cele_doua_placi.jpg)](docs/images/montaj/08_montaj_cele_doua_placi.jpg) | [![Drivere TD62783AD](docs/images/montaj/09_montaj_drivere_TD62783AD.jpg)](docs/images/montaj/09_montaj_drivere_TD62783AD.jpg) | [![Legături](docs/images/montaj/07_montaj_legaturi_spate.jpg)](docs/images/montaj/07_montaj_legaturi_spate.jpg) |

### Ce mai e de făcut

**Placa originală** ✅

- [x] Totul eliminat de pe ea. A rămas doar transformatorul care alimentează filamentul (pinii 1 și 27).

**Cablaj, conform schemei v2.0**

- [ ] Ieșirile TD62783AD → pinii tubului: 23 de fire, după tabelul din [HARDWARE.md §3](docs/HARDWARE.md#alocarea-canalelor).
- [ ] ESP32 ↔ 74HC595D (GPIO 25, 26, 27, 14 + 3,3V + GND), RTC DS3231 (GPIO 21/22), DHT22 (GPIO 4 + R1 10 kΩ), cele 3 butoane (GPIO 32/33/19 → GND).
- [ ] Alimentarea: sursa de 30V → pinul 9 al lui TD62783AD și DFR0379, reglat la 5,0V → pinul 5V al ESP32. Masă comună.
- [ ] Filamentul: înfășurarea transformatorului legată și la GND-ul noului circuit. Fără referință la masă, tubul nu se aprinde corect.
- [ ] Verificare cu multimetrul înainte de prima pornire: fără scurt între 30V, 3,3V și GND; pinii 9 și 10 ai lui TD62783AD neinversați.

**Pornire și software**

- [ ] Prima scriere a firmware-ului cu `TEST_MODE 1`. Se verifică ordinea segmentelor a–g (pinii 7/8/9).
- [ ] Firmware normal, aplicația Android, setarea rețelei Wi-Fi.
- [ ] Opțional: carcasă printată 3D.

**Opționale, nu sunt în schemă — doar dacă apar probleme la test**

| Problemă observată | Ce adaugi |
|---|---|
| Umbre: segmente aprinse slab pe cifrele vecine | rezistențe pull-down de 47–100 kΩ de la ieșirile TD62783AD la GND |
| Display-ul licărește scurt când pornește ESP32 | rezistență de 10 kΩ de la OE (pinul 13 al registrelor) la 3,3V |
| Afișaj instabil, caractere greșite aleator | 100 nF + 10 µF lângă pinii 9/10 ai lui TD62783AD (la 74HC595D, C1–C3 sunt deja în schemă) |

## Schema electrică

[![Schema electrică](docs/schema/schema_electrica.svg)](docs/schema/schema_electrica.svg)

🔍 [Versiunea interactivă](https://htmlpreview.github.io/?https://github.com/sensoriulian/vfd-tub-ceas/blob/main/docs/schema/schema_electrica.html): zoom, inspector, tabel pin-la-pin.
Schema v2.0: ESP32, RTC, DHT22, 3 butoane, OE pe GPIO 14.
⚠️ Vezi [diferențele față de HARDWARE.md](docs/schema/README.md#️-diferențe-față-de-hardwaremd) înainte de lipire.

## Descărcări

📦 **[Releases → latest](https://github.com/sensoriulian/vfd-tub-ceas/releases/latest)**:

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
| Comandă piese TME | ✅ comandate 14.12.2026, sosite 21.12.2026 |
| Montaj plăci logică + putere (6 cipuri + legături între ele) | ✅ făcut |
| Cablaj spre tub / ESP32 / periferice | ⏳ în lucru (vezi [Ce mai e de făcut](#ce-mai-e-de-făcut)) |
| Firmware ESP32 v2.1 (DHT22, butoane, Wi-Fi, BLE, OTA, format ceas) | 🧪 în [firmware/vfd_clock](firmware/vfd_clock) — netestat pe hardware |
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

Observații față de documentația din `docs/gemini/`:

1. **Numărul de canale.** Display-ul are 15 grile + 10 anozi = 25 de linii, iar 3 perechi dau 24.
   Pentru ceas nu sunt necesare **virgula (pin 26) și apostroful (pin 10)**, deci rămân **23 de linii** și
   **3 perechi sunt suficiente**. Cei doi pini rămân neconectați. Firmware-ul merge neschimbat: biții lor
   ies din lanț, fără efect. A 4-a pereche e necesară doar dacă vrei și virgula/apostroful.
2. **Rezistențele pull-down** (opționale). TD62783 doar „trage sus”. Dacă la test apar umbre pe cifrele vecine,
   se adaugă 47–100 kΩ de la ieșiri la GND. Nu sunt în schemă.
3. **Referința filamentului.** Placa originală a fost golită; din ea a rămas doar transformatorul pentru filament.
   Înfășurarea filamentului trebuie legată și la GND-ul noului circuit (sursa de 30V, ESP32, drivere).
   Altfel, tensiunea dintre filament și grile/anozi nu e definită și tubul nu se aprinde corect.
