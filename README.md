<p align="center">
  <img src="site/images/wled-dial-banner.png" width="100%" alt="WLED Dial">
</p>
<p align="center">
  <a href="https://github.com/Elecrow-RD/CrowPanel-1.28inch-HMI-ESP32-Rotary-Display-240-240-IPS-Round-Touch-Knob-Screen"><img src="site/images/badges/board.svg" alt="CrowPanel ESP32-S3"></a>
  <a href="https://platformio.org/"><img src="site/images/badges/build.svg" alt="Build with PlatformIO"></a>
  <a href="https://kno.wled.ge/interfaces/json-api/"><img src="site/images/badges/api.svg" alt="WLED JSON API"></a>
  <a href="https://kno.wled.ge/"><img src="site/images/badges/wiki.svg" alt="WLED documentation"></a>
  <a href="https://wled.discourse.group/"><img src="site/images/badges/forum.svg" alt="WLED community forum"></a>
</p>

<p align="center">
  <a href="https://jayajosh.github.io/WLED-Dial/install/"><strong>Install WLED Dial over USB</strong></a>
  &nbsp;·&nbsp; <a href="https://jayajosh.github.io/WLED-Dial/">Try the dial simulator</a>
  &nbsp;·&nbsp; <a href="docs/INSTALL.md">Installation and recovery</a>
</p>

# Welcome to WLED Dial! 👋

**WLED Dial** is a rotary remote for [WLED](https://github.com/wled/WLED). Turn it to dim the lights, press it for power, or swipe the round screen to pick a colour or browse your presets.

The dial runs on an **[Elecrow CrowPanel 1.28″](https://www.elecrow.com/crowpanel-1-28inch-hmi-esp32-rotary-display-240-240-ips-round-touch-knob-screen.html)** and talks directly to your existing WLED controller over Wi-Fi. Your LED strips stay connected to WLED. You can keep using the app alongside the dial.

<p align="center">
  <p align="center" width="100%">
  <video src="[https://github.com/user-attachments/assets/563d36e5-1c92-49e6-aa88-c873a20ddf1d](https://github.com/jayajosh/WLED-Dial/blob/master/site/video/wled-dial.mp4)" width="80%" controls></video>
  </p>
</p>

## 🎛️ User interface

<p align="center">
  <img src="site/images/brightness.svg" width="32%" alt="Brightness at 72 percent">
  <img src="site/images/colour.svg" width="32%" alt="Colour wheel with turquoise selected">
  <img src="site/images/presets.svg" width="32%" alt="Preset wheel with Aurora selected">
</p>

*Brightness → Colour → Presets. Choose Palette instead of Colour under Rotary Controls → Second page. Unsupported modes and empty preset lists are skipped.*

**Try it without hardware.** Open the [project page](https://jayajosh.github.io/WLED-Dial/) and select **Try the dial** to explore all three modes with simulated lights.

| Control | What happens |
| --- | --- |
| Press | Switch the lights on or off and remember the last brightness. |
| Swipe up or down | Browse available modes. A swipe cancels a pending selection. |
| Swipe left or right | Visit an enabled controller, custom group or All Lights. |
| Double tap | Cancel a selection or undo the last supported edit. |
| Hold the screen | Show the address and maintenance code for 20 seconds. |
| Turn in Brightness | Dim or brighten the strip while the current effect keeps running. |
| Turn in Colour | Choose a hue and switch the main segment to Solid. Your saved preset stays intact. |
| Turn in Palette | Browse palettes and pause to apply. The current effect stays active. Some effects, including Solid, ignore palettes. |
| Turn in Palette Presets | Browse a saved list of palettes. Pause to apply only the palette, or swipe away to cancel. |
| Turn in Presets | Browse the list. Pause on a preset for 450 ms to recall it. |

## ⚙️ Features

- **Local control.** The dial uses WLED’s [JSON API](https://kno.wled.ge/interfaces/json-api/) over your network. It works without a cloud account, broker or Home Assistant.
- **Two-way updates.** Change the brightness in WLED and the dial picks it up on its next refresh.
- **Startup behaviour.** The dial reads the current state first, so powering it up leaves your lights as they were.
- **Saved presets.** The dial reads the names and IDs already on your controller. You can keep editing them in [WLED](https://kno.wled.ge/features/presets/).

> **Owner testing in progress.** Check [known limitations](docs/KNOWN_ISSUES.md) and [hardware acceptance](docs/HARDWARE_TESTS.md). Earlier hardware results do not establish stability for this build.

## 💾 Compatible hardware

| Part | Tested setup |
| --- | --- |
| Dial | [Elecrow CrowPanel 1.28″ rotary display](https://www.elecrow.com/crowpanel-1-28inch-hmi-esp32-rotary-display-240-240-ips-round-touch-knob-screen.html) |
| Microcontroller | ESP32-S3 with 16 MB flash and 8 MB PSRAM |
| Screen | 240 × 240 round IPS display with capacitive touch |
| Lighting | Up to eight WLED controllers on your local network |

## 🚀 Quick start

New to WLED? Start with the [WLED quick start guide](https://kno.wled.ge/basics/getting-started/) and make sure you can control your lights from the WLED web interface.

**Already running WLED?** Leave its firmware in place. Install WLED Dial on the CrowPanel only. See [installation and recovery](docs/INSTALL.md) for factory and OTA images.

**[Open the USB web installer →](https://jayajosh.github.io/WLED-Dial/install/)** Use desktop Chrome or Edge and a USB data cable. This release candidate still needs physical USB testing. Check the selected board and download a private backup before confirming. Choose **Update my dial** for a compatible WLED Dial, or **Fresh install** to erase the dial and start over. For a local copy, [build and serve the installer](docs/BUILD.md#usb-web-installer).

## Setup and settings

1. Join the displayed setup network in a trusted location. Open the displayed HTTP address if the setup page does not appear. Save 2.4 GHz Wi-Fi credentials and protect the hotspot.
2. Hold the touchscreen for 1.5 seconds. Open the indicated address on your LAN. **WLED Controllers** scans automatically for WLED services advertised over mDNS. Select a result, use **Test**, then save. Use **Scan again** or add a hostname/IP manually if a controller is missing.
3. In **Rotary Controls → Second page**, choose **Colour** (default) or **Palette** for all targets. Under **Optional pages**, check the controls you want after Presets, then **Save & Restart**. All extras start unchecked. For **Palette Presets**, enter exact WLED names in order, such as `Ocean|Rainbow|Forest`, or leave blank for all visible palettes. Names missing from the selected controller are skipped. LED & Hardware controls sleep and wake. The first wake gesture is consumed.
4. Reorder targets and manage groups in WLED Controllers. Group segment IDs affect palette edits. Standard power and brightness affect the whole device. All Lights switches all off if any are on.
5. All Lights Presets manages local copies. Capture or import from a reachable device, then edit, assign or disable copies. Enable **Scenes** for pages with matching assignments. Palette Presets are saved in the configuration backup. Save scene and configuration backups separately. Keep backups private and review [security](SECURITY.md).

<details>
<summary><strong>Build from a firmware checkout with PlatformIO</strong></summary>

You’ll need the dial firmware source, including `platformio.ini` and `src/`, plus [PlatformIO](https://platformio.org/).

1. Start from a clean copy with no `include/config.local.h`.
2. Back up your current installation.
3. Build from the firmware project root and identify the CrowPanel’s serial port.

```sh
pio run -e room
pio device list
```

4. Save a recovery copy of any demo you want to keep. Close the serial monitor and replace `COM4` below with the port you identified. Upload only after the build succeeds.

```sh
pio run -e room -t upload --upload-port COM4
pio device monitor --port COM4 --baud 115200
```

5. Follow setup above. Check that the dial picks up the device name and brightness.

Keep your local configuration and compiled firmware private. Both can contain Wi-Fi credentials.

</details>

## 🗺️ Roadmap

| Milestone | Development milestones and proposals |
| --- | --- |
| **v0.6** | Set up Wi-Fi, the controller and display options from a browser. |
| **v0.7** | Swipe between lights, create groups and control the room from All Lights. |
| **v0.8** | Add compatible white and colour temperature controls, effects and a shared preset library. |
| **v0.9** | Test upgrades, recovery and long-running connections. |
| **v1.0** | Publish a stable build and setup guide for the supported board. |
| **USB installer** | Browser installation for the CrowPanel 1.28″ is in testing. Custom builds remain a proposal. |
| **v1.1** | **Compatibility with any rotary display** — Add configurable hardware profiles for different screens, encoders, buttons and touch inputs. |

See the [build guide](docs/BUILD.md), [contributor guide](CONTRIBUTING.md) and [dependency notes](docs/DEPENDENCIES.md). The owner has not selected a project licence.

## 🤝 Contributing

Testing a build? Useful reports include the dial version, your board revision, the WLED version, what you did and what happened. For reconnect issues, mention whether the dial lost power or just lost Wi-Fi. Remove network details and credentials from logs before sharing.

## 💡 Thanks

WLED Dial is an independent community project for [WLED](https://github.com/wled/WLED). Thanks to [Aircoookie](https://github.com/Aircoookie), the WLED contributors and everyone who maintains the [documentation](https://kno.wled.ge/). The pixel LEDs above are a nod to WLED’s README.

[WLED on GitHub](https://github.com/wled/WLED) · [WLED knowledge base](https://kno.wled.ge/) · [WLED forum](https://wled.discourse.group/) · [PlatformIO](https://platformio.org/)
