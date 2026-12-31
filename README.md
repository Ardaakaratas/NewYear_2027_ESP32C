# ESP32-C3 New Year 2027 OLED Show

Simple New Year 2027 project built on an **ESP32-C3 Super Mini**, a **1.3" SH1106 I2C OLED (128×64)**, two push buttons, and a buzzer. Powered over USB-C.

## Video 

https://github.com/user-attachments/assets/1c3bb38b-f6b5-4623-a021-d9d0c61d9cc6

## Modes

- **Countdown:** Idles at `00:00:10` with falling snow. Long-pressing Button 2 starts a 10-second countdown, then triggers a 4-scene 2027 animation (fireworks, confetti, Christmas tree, city skyline) and plays *"We Wish You a Merry Christmas"*.
- **Fireworks:** Gravity-based fireworks over a city skyline.
- **Snow Globe:** Animated pine tree with snowfall (Button 2 adds wind).
- **2027 Fortune Wheel:** Picks a random 2027 message on button press.

## Controls

| Button | Pin | Short Press | Long Press |
| :--- | :---: | :--- | :--- |
| **Button 1** | `GPIO 3` | Switch mode | Play / stop melody |
| **Button 2** | `GPIO 4` | Action (fireworks / wind / spin) | Start 10s countdown |

## Wiring (ESP32-C3 Super Mini)

| ESP32-C3 Pin | Connection |
| :--- | :--- |
| `GPIO 5` | Buzzer `+` |
| `GPIO 6` | OLED `SDA` |
| `GPIO 7` | OLED `SCL` |
| `3V3` | OLED `VCC` |
| `GND` | Common GND (OLED, buttons, buzzer `-`) |
| `GPIO 3` | Button 1 (`INPUT_PULLUP`) |
| `GPIO 4` | Button 2 (`INPUT_PULLUP`) |

## Build Notes

- **Board:** `Nologo ESP32C3 Super Mini` (or `ESP32C3 Dev Module`) with **USB CDC On Boot: Enabled**
- **Library:** `U8g2`
- **Display:** Configured for `SH1106` (`0x3C` / `0x3D` auto-detected). Set `#define USE_SSD1306 1` if using an `SSD1306` panel.
- **Audio:** Driven with ESP32 LEDC PWM at low duty cycle (`~7%`) to keep the buzzer soft, running non-blocking alongside the 30 FPS display loop.

---

## License

Released under the [MIT License](LICENSE).

Built by **Arda Karataş** — Electrical & Electronics Engineering Student at Süleyman Demirel University · [solderlog.com](https://solderlog.com)
