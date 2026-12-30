# Dependencies and distribution review

The project has no selected licence. The owner must decide the terms for original code and artwork and review distribution obligations before publication. Preserve upstream notices and provide corresponding sources and relinking materials where required.

| Component | Pinned version | Upstream terms to review |
|---|---|---|
| [PlatformIO Espressif32](https://github.com/platformio/platform-espressif32) | 6.12.0 | Apache-2.0, build tooling |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) | 2.0.17 | LGPL-2.1; bundled ESP-IDF and libraries have individual terms |
| [LovyanGFX](https://github.com/lovyan03/LovyanGFX/tree/3f78b7058fca0fd1fc1ddb32f75a18262e01d440) | 1.2.26 | MIT and BSD-2-Clause; review included driver, font and graphics notices |
| [LVGL](https://github.com/lvgl/lvgl) | 9.1.0 | MIT; review bundled font notices |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) | 7.4.2 | MIT |
| [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) | 1.16.0 | LGPL-3.0 |
| [esptool-js](https://github.com/espressif/esptool-js) | 0.8.0 | Apache-2.0, Web Serial installer |
| [esp-flasher-stub](https://github.com/espressif/esp-flasher-stub) | 1.5.0 | Apache-2.0 or MIT, RAM flasher |
| [pako](https://github.com/nodeca/pako) and [atob-lite](https://github.com/hughsk/atob-lite) | 2.2.0 and 2.0.0 | MIT and Zlib; MIT |
| [esbuild](https://github.com/evanw/esbuild) | 0.28.2 | MIT, build tooling |

The installer build includes the licence files for the four PlatformIO libraries, links to the framework sources and notices for the bundled npm packages in [Third-party notices](https://jayajosh.github.io/WLED-Dial/install/dist/notices.txt). The hosted installer's **Firmware files and checksums** section links to the source revision used by GitHub Actions. The [build guide](BUILD.md) explains how to compile and relink it with the libraries listed above.

See [board references](HARDWARE.md) for Elecrow provenance. WLED runs independently and is contacted via its JSON API. Review attribution, trademark use, artwork ownership, SDK binary terms and bundled third-party notices before distributing binaries. This inventory does not grant a licence.
