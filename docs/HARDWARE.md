# Elecrow CrowPanel 1.28″ rotary display

Use the settings from the working unit first. The reference below identifies a fallback when the local sketch or its build settings are missing. Confirm the PCB revision before changing a pin.

## Hardware reference

The vendor describes an ESP32-S3R8 with 16 MB flash, 8 MB PSRAM and a 240 × 240 round IPS display. The following map comes from [Elecrow's Arduino sketch][sketch] at revision `2222c0532145ff35e7b3f4a8ead2722f97eaecc3`.

| Component | ESP32-S3 GPIO | Reference behaviour |
| --- | --- | --- |
| Board enables | 1, 2 | Both driven HIGH before display and touch initialisation |
| GC9A01 SPI | SCLK 10, MOSI 11, DC 3, CS 9, reset 14 | SPI2, mode 0, no MISO, 80 MHz write in the example |
| Backlight | 46 | PWM, initially 50% in the example |
| CST816D touch | SDA 6, SCL 7, reset 13, interrupt 5 | `Wire1`, I²C address `0x15`, see [touch driver][touch] |
| Rotary encoder | A 45, B 42 | Read both channels. Check direction and counts per detent on hardware. |
| Knob press | 41 | Internal pull-up, active LOW |
| Indicator and ambient LEDs | Indicator 40, RGB data 48 | The demo drives five pixels. These are independent of the WLED strip. |

The panel uses RGB565, inversion enabled and `rgb_order = false` in the reference. Show labelled red, green and blue patches before changing byte order. Test rotation and touch together. Keep the display backlight level independent of WLED power and brightness.

## Reproducing the example

- Look for the working sketch, local board settings, library metadata and `lv_conf.h` before choosing versions. Record the exact working combination.
- The [repository README][repo] lists LVGL 8.3.11, while the [bundled header][lvgl] and the generated UI identify **LVGL 9.1.0**. The sketch calls `lv_display_create` and `lv_display_set_buffers`. Follow the actual source APIs. The bundled [LovyanGFX metadata][lgfx] reports 1.2.26.
- The example uses `ledcAttach(pin, frequency, resolution)`. Check the Arduino-ESP32 core major version. The [Espressif migration guide][ledc] explains the change from channel-based setup in 2.x. If using 2.x, adapt the backlight implementation in one place.
- The generic [PlatformIO DevKitC-1 profile][pio] defaults to an 8 MB board without PSRAM. Match the physical module's flash, partition layout, octal PSRAM and USB mode. Confirm memory at boot before allocating the display buffers.
- Two full RGB565 frame buffers require 230,400 bytes. Check allocations and wait for any DMA transfer to complete before returning the buffer to LVGL. Use partial buffers if needed. Bound the touch driver's retry loops so a missing I²C reply cannot freeze rendering.

Use the vendor code as a reference. Keep the demo source and recovery images separate from the project's firmware and check licensing before redistributing third-party files.

[repo]: https://github.com/Elecrow-RD/CrowPanel-1.28inch-HMI-ESP32-Rotary-Display-240-240-IPS-Round-Touch-Knob-Screen/tree/2222c0532145ff35e7b3f4a8ead2722f97eaecc3
[sketch]: https://github.com/Elecrow-RD/CrowPanel-1.28inch-HMI-ESP32-Rotary-Display-240-240-IPS-Round-Touch-Knob-Screen/blob/2222c0532145ff35e7b3f4a8ead2722f97eaecc3/example/Arduino/RotaryScreen_1_28/RotaryScreen_1_28.ino
[touch]: https://github.com/Elecrow-RD/CrowPanel-1.28inch-HMI-ESP32-Rotary-Display-240-240-IPS-Round-Touch-Knob-Screen/tree/2222c0532145ff35e7b3f4a8ead2722f97eaecc3/example/Arduino/RotaryScreen_1_28
[lvgl]: https://github.com/Elecrow-RD/CrowPanel-1.28inch-HMI-ESP32-Rotary-Display-240-240-IPS-Round-Touch-Knob-Screen/blob/2222c0532145ff35e7b3f4a8ead2722f97eaecc3/example/Arduino/libraries/lvgl/lvgl.h
[lgfx]: https://github.com/Elecrow-RD/CrowPanel-1.28inch-HMI-ESP32-Rotary-Display-240-240-IPS-Round-Touch-Knob-Screen/blob/2222c0532145ff35e7b3f4a8ead2722f97eaecc3/example/Arduino/libraries/LovyanGFX/library.properties
[ledc]: https://docs.espressif.com/projects/arduino-esp32/en/latest/migration_guides/2.x_to_3.0.html
[pio]: https://docs.platformio.org/en/latest/boards/espressif32/esp32-s3-devkitc-1.html
