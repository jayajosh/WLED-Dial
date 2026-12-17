# Version goals

**v0.6** is active through **v0.6.6**. Later milestones are proposals.

| Version | Goal | Evidence that it works |
| --- | --- | --- |
| **v0.5** | Single WLED controller, board only | Turn, press and swipe on the physical dial. The light and full-colour display agree. A lost connection recovers without stale writes. |
| **v0.5.5** | Presets, physical ring and undo | Browse saved names clockwise, pause to recall, double-tap to undo from any page. Check the five LEDs against brightness and colour. |
| v0.6.0 | ESP32 web interface and NVS | Open the WLED-style settings locally; saved changes survive reboot. |
| v0.6.1 | Wi-Fi and recovery | Join from setup, recover automatically or hold the knob at boot. |
| v0.6.2 | WLED and custom name | Change the single endpoint and override or follow its name. |
| v0.6.3 | Display, RGB ring and timeout | Independent limits, sleep and wake. |
| v0.6.4 | Rotary adjustments | Step sizes, direction and preset pause match the saved settings. |
| v0.6.5 | Backup, restore and reset | Restore a password-free backup or return to setup. |
| v0.6.6 | Manual OTA | Update the inactive slot, reboot and retain settings. |
| v0.7 | Devices and groups | Add or remove controllers. Swipe horizontally between them and an All view. After five idle minutes, sleep and return to All → Brightness on wake. Show partial failures. |
| v0.8 | More lighting modes | Expose colour temperature, presets and effects only where supported. A different controller can offer a different set of modes. |
| v0.9 | Reliability and distribution | Verify a clean checkout, firmware upgrade, configuration recovery and a long reconnect test. Produce a build without private settings. |
| v1.0 | First stable release | A second owner can install, configure, use and recover a documented supported board without editing source. |

## Questions for later builds

- For a group with different starting values, should the dial set every light to the same value or preserve their relative brightness?
- Can the existing WLED integration in Home Assistant handle the desired automations? Add a direct integration or MQTT only for a specific gap.
- Which actions would a first custom module need? Use a real extension to design the API. Keep the core useful without extensions.

[Acceptance tests](TESTING.md) · [Back to overview](../README.md)
