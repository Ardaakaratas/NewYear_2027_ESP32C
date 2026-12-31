# NewYear_2027_ESP32C
# ESP32-C3 New Year 2027 Pocket OLED Show

[![MCU](https://img.shields.io/badge/MCU-ESP32--C3%20Super%20Mini-1e293b?style=flat-square)](https://www.espressif.com/en/products/socs/esp32-c3)
[![Display](https://img.shields.io/badge/Display-1.3%22%20SH1106%20I2C%20OLED-0f766e?style=flat-square)](#hardware--bill-of-materials)
[![Audio](https://img.shields.io/badge/Audio-LEDC%20PWM%20Music--Box-d97706?style=flat-square)](#firmware--engineering-notes)
[![FPS](https://img.shields.io/badge/Render-30%20FPS%20Non--Blocking-2563eb?style=flat-square)](#firmware--engineering-notes)
[![License](https://img.shields.io/badge/License-MIT-64748b?style=flat-square)](LICENSE)

An interactive, pocket-sized **New Year 2027 OLED celebration gadget** built with an **ESP32-C3 Super Mini**, a **1.3" 128×64 I2C OLED display**, two tactile push buttons, and a buzzer. Featuring a **30 FPS non-blocking particle physics engine**, an **on-demand 10-second New Year countdown**, a **4-scene animated finale**, and a **soft LEDC PWM music-box rendition of *"We Wish You a Merry Christmas"***, it runs directly from any USB-C port or 5V power bank.

## Video


https://github.com/user-attachments/assets/1c3bb38b-f6b5-4623-a021-d9d0c61d9cc6



---

## Features & 4 Interactive Modes

1. **`YILBASI 2027` — On-Demand 10-Second Countdown & 4-Scene Finale**
   - Idles cleanly at `00:00:10` with falling parallax snow.
   - **Long-press Button 2 (`GPIO 4`) from any screen** to launch a dramatic **10 → 1** full-screen countdown with accelerating snow, inverted flash beats on `3..2..1`, shrinking progress bar, and crisp soft clock ticks.
   - At **`00:00:00`**, bursts automatically into *"We Wish You a Merry Christmas"* and cycles seamlessly through **4 rich visual finale scenes** (~4.2 s each):
     1. **Shockwave Rings + Multi-Wave Fireworks + `HOS GELDIN 2027`**
     2. **Spinning Confetti Shower + Sine-Wave Bouncing `2 0 2 7` + `MUTLU YILLAR!`**
     3. **Decorated Pine Tree + Blinking Lights + Pixel Gift Boxes + Snow**
     4. **Twinkling City Skyline Silhouette + Giant Night-Sky Fireworks**
2. **`2027 SHOW` — Interactive Fireworks Physics Sandbox**
   - Launches gravity-simulated fireworks over a twinkling city skyline; short-press **Button 2** to fire extra twin rockets on demand.
3. **`KAR KURESI` — Shakeable Snow Globe**
   - Scrolling New Year ticker, blinking decorated pine tree, gift boxes, and parallax snowfall; short-press **Button 2** to inject wind gusts like shaking a real snow globe.
4. **`2027 SANS CARKI` — New Year Fortune Wheel**
   - Decelerating wheel animation that picks a randomized 2027 fortune (*"FULL AA DONEM!"*, *"TEKNOFEST 1.LIK!"*, *"DEVRE TEKTE OK!"*, *"0 BUG 0 HATA!"*, etc.) with soft mechanical clicks.

### Button Controls

| Button | GPIO | Short Press | Long Press (`≥ 0.55 s`) |
| :--- | :---: | :--- | :--- |
| **Button 1 (`MODE`)** | `GPIO 3` | Cycle modes (`Countdown` → `Fireworks` → `Snow Globe` → `Fortune Wheel`) | **Play / Stop** *"We Wish You a Merry Christmas"* on any screen |
| **Button 2 (`ACTION`)** | `GPIO 4` | Launch extra fireworks / shake snow globe / spin fortune wheel | **Start (or restart) the 10-second countdown → 2027 Finale** from anywhere |

---

## Hardware & Bill of Materials

| Component | Qty | Specification / Notes |
| :--- | :---: | :--- |
| **ESP32-C3 Super Mini** | 1 | 32-bit RISC-V 160 MHz, 4 MB Flash, USB-C |
| **1.3" I2C OLED Display** | 1 | 128×64 monochrome, `SH1106` controller (default; `SSD1306` supported via 1-line toggle), `3.3V` |
| **Tactile Push Buttons** | 2 | 4-pin or 2-pin momentary switches (wired diagonally using internal `INPUT_PULLUP`) |
| **Buzzer** | 1 | Passive buzzer recommended for full musical notes (active buzzer also works for soft rhythmic chimes; optional — firmware runs silently without it) |
| **Breadboard & Jumpers** | 1 set | Solderless breadboard + jumper wires |
| **Power Supply** | 1 | USB-C cable from laptop or 5V power bank |

---

## Pinout & Wiring Guide

> **Orientation Check:** Hold the **ESP32-C3 Super Mini** with the **USB-C port at the TOP** and the **ESP32-C3 IC + red ceramic antenna facing UP toward you**.

### Pin Mapping

| ESP32-C3 Pin | Physical Position (from USB-C) | Connected To | Function / Notes |
| :--- | :--- | :--- | :--- |
| **`GPIO 5`** | Left row, 1st pin | Buzzer `(+)` | Hardware LEDC PWM soft music-box audio |
| **`GPIO 6`** | Left row, 2nd pin | OLED `SDA` | Hardware I2C Data (`400 kHz`) |
| **`GPIO 7`** | Left row, 3rd pin | OLED `SCL` | Hardware I2C Clock (`400 kHz`) |
| **`GND (G)`** | Right row, 2nd pin | Common Breadboard `(-)` Rail | Shared ground for OLED, both buttons, and Buzzer `(-)` |
| **`3V3`** | Right row, 3rd pin | OLED `VCC` | Regulated `3.3V` supply (leave `5V` pin disconnected) |
| **`GPIO 4`** | Right row, 4th pin | Button 2 (diagonal leg 1) | `INPUT_PULLUP` — Action / Start Countdown |
| **`GPIO 3`** | Right row, 5th pin | Button 1 (diagonal leg 1) | `INPUT_PULLUP` — Mode / Toggle Music |
| **`GPIO 8`** | Onboard (unwired) | Built-in Blue LED | Active-LOW beat & countdown sync indicator |

> **4-Pin Push Button Tip:** Straddle each 4-pin button across the breadboard center trench and wire **only two diagonally opposite legs** (e.g., Top-Left → GPIO, Bottom-Right → GND). Leave the other two legs disconnected.

### ESP32-C3 Super Mini Pinout Reference

![ESP32-C3 Super Mini Pinout](docs/esp32c3_pinout.png)

### Complete Wiring Diagram

![ESP32-C3 New Year 2027 Wiring Diagram](docs/wiring_diagram.png)

---

## Firmware & Engineering Notes

- **100% Non-Blocking Audio & Animation Architecture:** Both the melody sequencer (`updateAudioAndLed()`) and all visual effects run purely off `millis()` timers with **zero `delay()` calls** inside `loop()`. Animations stay locked at a smooth **30 FPS (`33 ms/frame`)** over `400 kHz` I2C while music plays and buttons remain instantly responsive.
- **Soft Music-Box LEDC PWM Audio:** Standard Arduino `tone()` outputs a loud, harsh `50%` duty-cycle square wave. Instead, this firmware attaches the ESP32-C3 hardware LEDC peripheral (`ledcAttach` / `ledcChangeFrequency`) at a **~7% duty cycle (`18/255`)** combined with crisp staccato note envelopes (`55%` on-time capped at `155 ms`), producing a gentle, pleasant music-box tone without harsh buzzing.
- **Lightweight 2D Particle & Procedural Graphics Engine:** Fits inside 26% of Flash and 5% of RAM while rendering gravity-accelerated firework sparks (`vy += 0.055`, drag `0.97`), expanding shockwave rings, spinning confetti, parallax snowfall, sine-wave bouncing typography, and a twinkling pixel-art city skyline.
- **Display Compatibility:** Automatically scans I2C (`0x3C` / `0x3D`) on boot. Configured for `SH1106` 1.3" panels by default; set `#define USE_SSD1306 1` at the top of the sketch if using an `SSD1306` display.
- **Passive vs. Active Buzzer Note:** A **passive buzzer** (exposed green PCB underneath) reproduces all musical pitches of *"We Wish You a Merry Christmas"* accurately. An **active buzzer** (black epoxy seal underneath) has a fixed internal oscillator and will produce a rhythmic chime instead. *(Never connect a bare 8 Ω speaker directly to a GPIO pin without a `220–330 Ω` series resistor.)*

---

## Build & Flash Instructions

### Option 1: Arduino IDE 2.x

1. **Install ESP32 Board Support:** Add `https://espressif.github.io/arduino-esp32/package_esp32_index.json` under **Settings → Additional Boards Manager URLs**, then install **`esp32`** in **Boards Manager**.
2. **Install Display Library:** Install **`U8g2`** (by oliver) via **Library Manager**.
3. **Open the Sketch:** Open [`firmware/esp32c3_newyear_2027/esp32c3_newyear_2027.ino`](firmware/esp32c3_newyear_2027/esp32c3_newyear_2027.ino).
4. **Board Settings (`Tools`):**
   - **Board:** `Nologo ESP32C3 Super Mini` *(or `ESP32C3 Dev Module`)*
   - **USB CDC On Boot:** **`Enabled`**
   - **Port:** Select your ESP32-C3 USB port
5. **Upload** and long-press **Button 2** to test the 10-second countdown and 4-scene finale!

### Option 2: `arduino-cli`

```bash
arduino-cli compile \
  --fqbn "esp32:esp32:nologo_esp32c3_super_mini:CDCOnBoot=cdc" \
  --upload \
  -p /dev/cu.usbmodem101 \
  firmware/esp32c3_newyear_2027
```

---

## Repository Structure

```text
ESP32C3_NewYear_2027/
├── README.md
├── LICENSE
├── .gitignore
├── docs/
│   ├── demo.mp4                 # Compressed hardware demo video with audio (< 10 MB)
│   ├── esp32c3_pinout.png       # Zoomed ESP32-C3 Super Mini top-view pinout (with GPIO 5 Buzzer)
│   └── wiring_diagram.png       # Complete breadboard, OLED, 2-button & buzzer wiring diagram
└── firmware/
    └── esp32c3_newyear_2027/
        └── esp32c3_newyear_2027.ino
```

---

## License

Released under the [MIT License](LICENSE).

Built by **Arda Karataş** — Electrical & Electronics Engineering Student at Süleyman Demirel University · [solderlog.com](https://solderlog.com)
