# Schema electrică interactivă (v2.0)

v2.0 adaugă **DHT22** (GPIO 4 + pull-up 10 kΩ), **3 butoane** (GPIO 32 Wi-Fi, 33 BT, 19 stingere VFD → GND, `INPUT_PULLUP`) și **OE-ul registrelor pe GPIO 14** (stingere / luminozitate PWM).

[`schema_electrica.html`](schema_electrica.html) se deschide în browser. Are zoom, pan, filtre pe straturi,
inspector pe click, tabel pin-la-pin, export SVG și print/PDF.

Pentru vizualizare direct de pe GitHub, fără descărcare:
https://htmlpreview.github.io/?https://github.com/sensoriulian/vfd-tub-ceas/blob/main/docs/schema/schema_electrica.html

## ⚠️ Diferențe față de [HARDWARE.md](../HARDWARE.md)

Schema e versiunea cu **3 perechi de cipuri (24 de canale)**. Până la o versiune actualizată, la lipire ține cont de:

| În schemă | Corect pentru acest display |
|---|---|
| 3× 74HC595D + 3× TD62783AD, CH1–CH24 | **4 perechi** (U1–U4 + U5–U8). Sunt 25 de linii: 15 grile + 10 anozi. Al 4-lea registru se leagă în cascadă din Q7S (pin 9) al lui U3. |
| Ieșirile TD62783AD merg direct la VFD | Pe fiecare ieșire folosită, o **rezistență pull-down de 47–100 kΩ spre GND**. Fără ea, segmentele licăresc. |
| „Sursă 30V DC” separată, filament din „alimentare separată” | Sursa e **placa originală**: **0V-ul plăcii = +30V**, **linia de −28V = GND**. Filamentul rămâne pe transformator (pinii 1 și 27). Vezi [HARDWARE.md §2](../HARDWARE.md#2-alimentare-și-referința-de-masă). |
| CH1–CH24 fără corespondență cu pinii tubului | Alocarea canal → pin VFD e în [HARDWARE.md §3](../HARDWARE.md#alocarea-canalelor). |
| OE (pin 13) direct pe GPIO 14 | GPIO 14 scoate impulsuri la pornirea ESP32. Pune un **pull-up de 10 kΩ de la OE la 3,3V**, ca display-ul să stea stins până pornește firmware-ul. |
| Decuplare doar la 74HC595D | Adaugă și **100 nF + 10 µF** între pinul 9 și pinul 10 la fiecare TD62783AD. |

Restul legăturilor din schemă corespund cu documentația:

- ESP32: GPIO 25/26/27 și I2C pe 21/22;
- 74HC595D: pinii 16, 10, 8, 13;
- TD62783AD: pinul 9 la VCC, pinul 10 la GND.
