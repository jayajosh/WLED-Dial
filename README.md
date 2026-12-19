<p align="center">
  <img src="site/images/wled-dial-banner.png" width="100%" alt="WLED Dial">
</p>
<p align="center">
  <img src="site/images/badges/firmware.svg" alt="Development build v0.7.8">
  <a href="https://github.com/Elecrow-RD/CrowPanel-1.28inch-HMI-ESP32-Rotary-Display-240-240-IPS-Round-Touch-Knob-Screen"><img src="site/images/badges/board.svg" alt="CrowPanel ESP32-S3"></a>
  <a href="https://platformio.org/"><img src="site/images/badges/build.svg" alt="Build with PlatformIO"></a>
  <a href="https://kno.wled.ge/interfaces/json-api/"><img src="site/images/badges/api.svg" alt="WLED JSON API"></a>
  <a href="https://kno.wled.ge/"><img src="site/images/badges/wiki.svg" alt="WLED documentation"></a>
  <a href="https://wled.discourse.group/"><img src="site/images/badges/forum.svg" alt="WLED community forum"></a>
</p>

# Welcome to WLED Dial! 👋

**WLED Dial** is a rotary remote for [WLED](https://github.com/wled/WLED). Turn it to dim the lights, press it for power, or swipe the round screen to pick a colour or browse your presets.

The dial runs on an **[Elecrow CrowPanel 1.28″](https://www.elecrow.com/crowpanel-1-28inch-hmi-esp32-rotary-display-240-240-ips-round-touch-knob-screen.html)** and talks directly to your existing WLED controller over Wi-Fi. Your LED strips stay connected to WLED. You can keep using the app alongside the dial.

## 🎛️ User interface

<p align="center">
  <img src="site/images/brightness.svg" width="32%" alt="Brightness at 72 percent">
  <img src="site/images/colour.svg" width="32%" alt="Colour wheel with turquoise selected">
  <img src="site/images/presets.svg" width="32%" alt="Preset wheel with Aurora selected">
</p>

*Illustrations of the three dial modes. Preset names come from your WLED controller.*

**Try it without hardware.** Download the project and open `site/index.html` in your browser. Select **Try the dial** to explore all three modes with simulated lights.

| Control | What happens |
| --- | --- |
| Press | Switch the lights on or off and remember the last brightness. |
| Swipe up or down | Move between Brightness, Colour and Presets without changing the lights. |
| Turn in Brightness | Dim or brighten the strip while the current effect keeps running. |
| Turn in Colour | Choose a hue and switch the main segment to Solid. Your saved preset stays intact. |
| Turn in Presets | Browse the list. Pause on a preset for 450 ms to recall it. |

## ⚙️ Features

- **Local control.** The dial uses WLED’s [JSON API](https://kno.wled.ge/interfaces/json-api/) over your network. It works without a cloud account, broker or Home Assistant.
- **Two-way updates.** Change the brightness in WLED and the dial picks it up on its next refresh.
- **Startup behaviour.** The dial reads the current state first, so powering it up leaves your lights as they were.
- **Saved presets.** The dial reads the names and IDs already on your controller. You can keep editing them in [WLED](https://kno.wled.ge/features/presets/).

> **Development build · v0.5.5**  
> Power, brightness and manual colour control have been tested on hardware. The dial has also read a list of three presets. Live preset recall and undo, cold starts and recovery after losing Wi-Fi still need testing.

## 💾 Compatible hardware

| Part | Tested setup |
| --- | --- |
| Dial | [Elecrow CrowPanel 1.28″ rotary display](https://www.elecrow.com/crowpanel-1-28inch-hmi-esp32-rotary-display-240-240-ips-round-touch-knob-screen.html) |
| Microcontroller | ESP32-S3 with 16 MB flash and 8 MB PSRAM |
| Screen | 240 × 240 round IPS display with capacitive touch |
| Lighting | One WLED controller reachable over local Wi-Fi |

## 🚀 Quick start

New to WLED? Start with the [WLED quick start guide](https://kno.wled.ge/basics/getting-started/) and make sure you can control your lights from the WLED web interface.

**Already running WLED?** Leave the firmware on your light controller in place. Flash WLED Dial to the CrowPanel only. This development version uses a local configuration file and a USB upload.

<details>
<summary><strong>Build from a firmware checkout with PlatformIO</strong></summary>

You’ll need the dial firmware source, including `platformio.ini` and `src/`, plus [PlatformIO](https://platformio.org/). The project page on its own contains no firmware.

1. If `include/config.local.h` is missing, copy `include/config.example.h` to that path.
2. Edit the local copy. Set `wifi_ssid`, `wifi_password` and `wled_host`. Use the WLED controller’s IPv4 address without a URL prefix.
3. Build from the firmware project root and identify the CrowPanel’s serial port.

```sh
pio run -e crowpanel
pio device list
```

4. Save a recovery copy of any demo you want to keep. Close the serial monitor and replace `COM4` below with the port you identified. Upload only after the build succeeds.

```sh
pio run -e crowpanel -t upload --upload-port COM4
pio device monitor --port COM4 --baud 115200
```

5. Check that the dial picks up the device name and brightness. If it shows **Offline preview**, check the local settings and rebuild.

Keep your local configuration and compiled firmware private. Both can contain Wi-Fi credentials.

</details>

## 🗺️ Roadmap

| Milestone | Planned work |
| --- | --- |
| **v0.6** | Set up Wi-Fi, the controller and display options from a browser. |
| **v0.7** | Swipe between lights, create groups and control the room from All Lights. |
| **v0.8** | Add compatible white and colour temperature controls, effects and a shared preset library. |
| **v0.9** | Test upgrades, recovery and long-running connections. |
| **v1.0** | Publish a stable build and setup guide for the supported board. |
| **v1.0.1** | **Installer / Quick Builder** — Choose your board and build options, then flash WLED Dial over USB from your browser. |
| **v1.1** | **Compatibility with any rotary display** — Add configurable hardware profiles for different screens, encoders, buttons and touch inputs. |

**How will All Lights presets work?** Imagine you like the Aurora preset on your desk strip. Import it once and the dial will keep a local copy of the lighting settings. Your shelves can then use the same look, even if their preset numbers are different. Importing will leave the original preset and the live lights untouched.

## 🤝 Contributing

Testing a build? Useful reports include the dial version, your board revision, the WLED version, what you did and what happened. For reconnect issues, mention whether the dial lost power or just lost Wi-Fi. Remove network details and credentials from logs before sharing.

## 💡 Thanks

WLED Dial is an independent community project for [WLED](https://github.com/wled/WLED). Thanks to [Aircoookie](https://github.com/Aircoookie), the WLED contributors and everyone who maintains the [documentation](https://kno.wled.ge/). The pixel LEDs above are a nod to WLED’s README.

[WLED on GitHub](https://github.com/wled/WLED) · [WLED knowledge base](https://kno.wled.ge/) · [WLED forum](https://wled.discourse.group/) · [PlatformIO](https://platformio.org/)
