# Version goals

**v0.5.5** is active. Later milestones are proposals.

| Version | Goal | Evidence that it works |
| --- | --- | --- |
| **v0.5** | Single WLED controller, board only | Turn, press and swipe on the physical dial. The light and full-colour display agree. A lost connection recovers without stale writes. |
| **v0.5.5** | Presets, physical ring and undo | Browse saved names clockwise, pause to recall, double-tap to undo from any page. Check the five LEDs against brightness and colour. |
| v0.6 | Settings served by the ESP32 | Configure Wi-Fi, one WLED address, name and display options in a browser. Settings survive a reboot and invalid settings have a recovery path. |
| v0.7 | Devices and groups | Add or remove controllers. Swipe horizontally between them and an All view. After five idle minutes, sleep and return to All → Brightness on wake. Show partial failures. |
| v0.8 | More lighting modes | Expose colour temperature, presets and effects only where supported. A different controller can offer a different set of modes. |
| v0.9 | Reliability and distribution | Verify a clean checkout, firmware upgrade, configuration recovery and a long reconnect test. Produce a build without private settings. |
| v1.0 | First stable release | A second owner can install, configure, use and recover a documented supported board without editing source. |

## Questions for later builds

- For a group with different starting values, should the dial set every light to the same value or preserve their relative brightness?
- Can the existing WLED integration in Home Assistant handle the desired automations? Add a direct integration or MQTT only for a specific gap.
- Which actions would a first custom module need? Use a real extension to design the API. Keep the core useful without extensions.

[Acceptance tests for v0.5.5](TESTING.md) · [Back to overview](../README.md)
