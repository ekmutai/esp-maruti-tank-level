# Water level monitor

ESP8266 (NodeMCU with built-in two-colour 0.96" OLED) that reads a float switch, shows the level on the OLED and Blynk, buzzes on a change, and texts via Africa's Talking when the water goes low.

## Wiring

![Wiring diagram](docs/wiring.jpeg)

| Part | Connection |
|---|---|
| PS1, 5V 2A adapter | +5V to VIN, GND to GND |
| BZ1, buzzer | D5 to GND |
| FS1, float switch | 5V rail to R3 |
| SW2, SPST switch | In parallel with FS1 (manual override, reads the same as a closed float) |
| R3, 10k | Switch side to D6 |
| R2, 20k | D6 to GND |
| SW1, R1 220Ω, LED1 | 5V rail through SW1 and R1 to LED1 to GND. Not connected to the ESP8266 |
| OLED | On-board |

D6 is the midpoint of the R3/R2 divider:

- FS1 or SW2 closed: 5V × 20k / 30k ≈ 3.3V, reads HIGH, tank is low
- Both open: pulled to GND through R2, reads LOW, tank is full

The firmware treats HIGH on D6 as "water low" (`PIN_LEVEL_WHEN_WATER_LOW` in `src/main.cpp`). A broken float wire or a dead 5V rail therefore reads as a full tank and raises no alarm.

## Build and flash

```
~/.platformio/penv/bin/pio run -t upload
```

Over Wi-Fi, from a computer on the same network as the board:

```
OTA_PASSWORD=$(sed -n 's/^#define OTA_PASSWORD "\(.*\)"/\1/p' include/secrets.h) ~/.platformio/penv/bin/pio run -e ota -t upload
```

If `water-level.local` does not resolve, add `--upload-port <board ip>`; the board logs its IP over serial when it joins Wi-Fi.

Secrets (Wi-Fi, Blynk, Africa's Talking, phone numbers) live in `include/secrets.h`, which is not committed.

Debounce logic test:

```
c++ -std=c++17 -Iinclude test/stable_input_test.cpp -o /tmp/stable_input_test && /tmp/stable_input_test
```
