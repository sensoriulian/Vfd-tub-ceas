# Hardware — VFD Futaba 15-MT-35G

## 1. Maparea pinilor display-ului (27 pini)

Obținută manual: 0V (prin 1 kΩ) aplicat simultan pe o grilă și un anod, cu filamentul alimentat.
Vezi [03_mapare_pini_test.jpg](images/03_mapare_pini_test.jpg) și [04_notite_anozi.jpg](images/04_notite_anozi.jpg).

### Filament

| Pin | Rol |
|---|---|
| 1 | Filament („LAMPA”), de la transformator, AC |
| 27 | Filament („LAMPA”), de la transformator, AC |

### Grile (15) — selectează poziția

| Pin | Grilă | Poziție |
|---|---|---|
| 3 | G0 | poziția de simboluri din stânga („E”, „—”, „I”, „II”) |
| 4 | S1 | cifra 1 (stânga) |
| 5 | S2 | cifra 2 |
| 6 | S3 | cifra 3 |
| 11 | S4 | cifra 4 |
| 12 | S5 | cifra 5 |
| 13 | S6 | cifra 6 |
| 14 | S7 | cifra 7 |
| 15 | S8 | cifra 8 |
| 16 | S9 | cifra 9 |
| 17 | S10 | cifra 10 |
| 18 | S11 | cifra 11 |
| 19 | S12 | cifra 12 |
| 20 | S13 | cifra 13 |
| 21 | S14 | cifra 14 (dreapta) |

### Anozi (10) — selectează segmentul

| Pin | Segment | Sigur? |
|---|---|---|
| 22 | a — sus | din notițe |
| 23 | b — dreapta sus | ✅ confirmat (21 + 23 = dreapta sus) |
| 24 | c — dreapta jos | din notițe |
| 7 | d — jos | **de verificat** |
| 8 | e — stânga jos | **de verificat** |
| 9 | f — stânga sus | **de verificat** |
| 2 | g — mijloc | probabil (singurul anod nefolosit de „0”) |
| 25 | punct | din notițe |
| 26 | virgulă | din notițe (pe foaia de test era marcat NC — de verificat) |
| 10 | apostrof | din notițe |

Cifra „0” se aprinde cu anozii 7, 8, 9, 22, 23, 24, deci a–f sunt în acest grup, iar g e aproape sigur pinul 2.
Ordinea exactă a–f se confirmă cu `TEST_MODE` din firmware.

### Nivelurile de tensiune măsurate

| Punct | Valoare |
|---|---|
| Filament (1–27) | AC mic, de la transformator; stă la ~−25V DC față de masa plăcii |
| Linia negativă a VFD | −24,87…−28V față de masa plăcii |
| Segment aprins | grilă + anod aduse la 0V (masa plăcii) |
| Segment stins | grilă/anod la nivelul −28V |

## 2. Alimentare și referința de masă

Ideea de bază: **refolosim exact potențialele plăcii originale, dar le redenumim.**

| Pe placa originală | În noul circuit | Folosit pentru |
|---|---|---|
| Linia de −28V | **GND** | GND ESP32, 74HC595D, TD62783AD, DFR0379 (IN−), capetele de jos ale pull-down-urilor |
| Masa plăcii (0V) | **+28V** | VCC TD62783AD (pin 9), DFR0379 (IN+) |
| Filament 1 / 27 | neschimbat | stă la ~+3V față de noul GND = polarizarea corectă |

```
 Placa originală                   Circuit nou
 ───────────────                   ───────────
  0V  (masă) ──────────────┬──────► TD62783AD VCC (pin 9)  ── „+28V”
                           └──────► DFR0379 IN+
                                       │ OUT 5V ──► ESP32 pin 5V
                                       │              │ 3V3 ──► 74HC595D VCC, RTC VCC
 −28V ─────────────────────┬──────► DFR0379 IN−
                           ├──────► GND ESP32 / RTC / 74HC595D / TD62783AD (pin 10)
                           └──────► capătul de jos al celor 25 rezistențe pull-down
 Transformator ──► pin 1 / pin 27 VFD (nu se modifică)
```

### Verificări OBLIGATORII înainte de prima pornire

1. **Procesorul M34203M4 e scos sau izolat.** Altfel se bate cu driverele noi pe aceleași linii.
2. **Pinii 2–26 ai display-ului sunt deconectați de pe placa veche** (dezlipiți sau trasee tăiate).
   Rămân legați doar 1 și 27 (filament).
3. **Curentul liniei de −28V.** ESP32 + logica consumă ~150–250 mA la 5V, adică ~50–80 mA din 28V
   prin buck. Test: încarcă linia cu ~470 Ω / 2 W (≈60 mA) între −28V și 0V. Dacă tensiunea scade
   sub ~24V sau filamentul se stinge, sursa e prea slabă și trebuie o sursă separată (vezi §6).
4. **Masa plăcii nu e legată la pământ (PE).** Când conectezi ESP32 prin USB la PC, masa PC-ului
   devine linia de −28V a plăcii. E sigur doar dacă placa e flotantă (transformator izolat, fără
   legătură la carcasă metalică împământată). La prima programare, ideal: placa veche **oprită**,
   ESP32 alimentat doar din USB.
5. **DFR0379 reglat la 5,0V înainte** de a lega ESP32.

## 3. Lanțul 74HC595D → TD62783AD

### 74HC595D (SO16), ×4 în cascadă

| Pin | Semnal | Legătură |
|---|---|---|
| 16 | VCC | 3V3 de la ESP32 |
| 8 | GND | GND (= −28V placă) |
| 14 | DS | reg. 0: GPIO 25; reg. 1–3: pin 9 al registrului anterior |
| 11 | SHCP (clock) | GPIO 26 — comun la toate |
| 12 | STCP (latch) | GPIO 27 — comun la toate |
| 13 | OE | GPIO 14, comun la toate (LOW = aprins, HIGH = stins, PWM = luminozitate) + pull-up 10 kΩ la 3V3 |
| 10 | MR | 3V3 (fără reset) |
| 9 | Q7′ | → DS (pin 14) al registrului următor |
| 15, 1–7 | Q0–Q7 | → IN1–IN8 ale TD62783AD pereche |

Condensator 100 nF între VCC și GND la fiecare cip.

### TD62783AD (SOP18), ×4

| Pin | Semnal | Legătură |
|---|---|---|
| 1–8 | IN1–IN8 | de la Q0–Q7 ale 74HC595D |
| 9 | VCC | „+28V” = masa plăcii originale |
| 10 | GND | GND (= −28V placă) |
| 18→11 | OUT1–OUT8 | spre pinii VFD + pull-down |

> Pinii 9/10 sunt cei din datasheet-ul Toshiba TD62783AP/AF ([05_datasheet_TD62783.jpg](images/05_datasheet_TD62783.jpg)).
> Verifică pe datasheet-ul Taejin înainte de lipire.

Condensator 100 nF + 10 µF între VCC (pin 9) și GND, lângă driver.

**Pull-down:** de la fiecare ieșire folosită (25 în total) câte o rezistență de **47–100 kΩ** spre GND.

### Alocarea canalelor

> **Montaj actual: 3 perechi (canalele 0–23).** Canalele 24 (virgulă, pin 26) și 25 (apostrof, pin 10)
> nu sunt cablate, pentru că ceasul nu le folosește. Pinii 10 și 26 ai tubului rămân liberi.

Canalul `n` = registrul `n / 8`, ieșirea `Q(n % 8)`. Registrul 0 e cel legat direct la ESP32.

| Canal | Registru / Q | Driver OUT | Pin VFD | Rol |
|---|---|---|---|---|
| 0 | R0 Q0 | D0 OUT1 | 3 | G0 (simboluri) |
| 1 | R0 Q1 | D0 OUT2 | 4 | S1 |
| 2 | R0 Q2 | D0 OUT3 | 5 | S2 |
| 3 | R0 Q3 | D0 OUT4 | 6 | S3 |
| 4 | R0 Q4 | D0 OUT5 | 11 | S4 |
| 5 | R0 Q5 | D0 OUT6 | 12 | S5 |
| 6 | R0 Q6 | D0 OUT7 | 13 | S6 |
| 7 | R0 Q7 | D0 OUT8 | 14 | S7 |
| 8 | R1 Q0 | D1 OUT1 | 15 | S8 |
| 9 | R1 Q1 | D1 OUT2 | 16 | S9 |
| 10 | R1 Q2 | D1 OUT3 | 17 | S10 |
| 11 | R1 Q3 | D1 OUT4 | 18 | S11 |
| 12 | R1 Q4 | D1 OUT5 | 19 | S12 |
| 13 | R1 Q5 | D1 OUT6 | 20 | S13 |
| 14 | R1 Q6 | D1 OUT7 | 21 | S14 |
| 15 | R1 Q7 | — | — | liber |
| 16 | R2 Q0 | D2 OUT1 | 22 | a |
| 17 | R2 Q1 | D2 OUT2 | 23 | b |
| 18 | R2 Q2 | D2 OUT3 | 24 | c |
| 19 | R2 Q3 | D2 OUT4 | 7 | d |
| 20 | R2 Q4 | D2 OUT5 | 8 | e |
| 21 | R2 Q5 | D2 OUT6 | 9 | f |
| 22 | R2 Q6 | D2 OUT7 | 2 | g |
| 23 | R2 Q7 | D2 OUT8 | 25 | punct |
| 24 | R3 Q0 | D3 OUT1 | 26 | virgulă |
| 25 | R3 Q1 | D3 OUT2 | 10 | apostrof |
| 26–31 | R3 Q2–Q7 | — | — | libere |

Dacă `TEST_MODE` arată că a–f sunt în altă ordine, **nu reflua firele**: modifici doar tabelul din firmware.

## 4. ESP32 DevKit V4

| GPIO | Legătură |
|---|---|
| 5V | DFR0379 OUT+ (5,0V) |
| GND | GND comun (= −28V placă) |
| 3V3 | VCC 74HC595D ×4, VCC RTC |
| 21 | SDA RTC |
| 22 | SCL RTC |
| 25 | DS (data) 74HC595D #0 |
| 26 | SHCP (clock) toate |
| 27 | STCP (latch) toate |
| 14 | OE toate 74HC595D (stingere / PWM) |
| 4 | DHT22 DATA (+ 10 kΩ la 3V3) |
| 32 | Buton 1 — Wi-Fi ON/OFF → GND |
| 33 | Buton 2 — Bluetooth ON/OFF → GND |
| 19 | Buton 3 — stingere VFD → GND |

Nu folosi VP (GPIO36) / VN (GPIO39) pentru alimentare: sunt intrări analogice.

## 5. Lista de piese

| Piesă | Cant. | Rol | Stare |
|---|---|---|---|
| MS-DIP/SMD1 (Solder Peak) | 4 | plăci prototip | de comandat TME |
| 74HC595D.118 (Nexperia, SO16) | 6 | registre (4 folosite + 2 rezervă) | de comandat TME |
| TD62783AD-TT (Taejin, SOP18) | 6 | drivere high-side (4 + 2 rezervă) | de comandat TME |
| POLOLU-2843 | 1 | step-down 5V fix (rezervă/alternativă) | de comandat TME |
| Rezistențe 47–100 kΩ | 25+ | pull-down ieșiri | de adăugat |
| Condensatori 100 nF | 8+ | decuplare | de adăugat |
| Condensatori 10 µF / 50V | 4 | decuplare drivere | de adăugat |
| DFR0379 | 1 | step-down 30V → 5V | deținut |
| ESP32 DevKit V4 (ESP-32D) | 1 | controler | deținut |
| RTC DS3231 ZS-042 | 1 | ceas cu baterie | deținut |

> Modulul ZS-042 are un circuit de încărcare pentru baterie (rezistență 200 Ω + diodă). Cu o baterie
> CR2032 (neîncărcabilă) se recomandă scoaterea diodei sau a rezistenței.

## 6. Variantă de rezervă: sursă separată

Dacă linia de −28V nu duce curentul necesar:

- ESP32 + logică dintr-un încărcător USB de 5V; **GND-ul lui = GND nou**.
- +28V dintr-un step-up (ex. XL6009) din acei 5V.
- Filamentul trebuie re-referențiat: transformatorul se deconectează de la linia negativă a plăcii
  și se leagă cu o priză mediană sau un capăt la GND-ul nou printr-o diodă Zener de ~3–4V
  (polarizarea de tăiere). Exact asta face și OpenVFD.
