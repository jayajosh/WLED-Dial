# Version goals

The `room` build is under release-candidate development. This table records historical plans. See [owner tests](HARDWARE_TESTS.md) and [current limitations](KNOWN_ISSUES.md) for release gates.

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
| v0.7.0 | Multiple controllers | Test, name, edit, enable, disable and remove IPv4 or hostname targets. Migrate all v0.6 links on first boot. |
| v0.7.1 | Horizontal navigation | Swipe both ways with wraparound, a position indicator, configurable order and compatible modes. Hide navigation with one device. |
| v0.7.2 | Custom groups and All Lights | Combine controllers into overlapping groups, exclude individual lights from All Lights and reorder all pages. Send each group action once per member. |
| v0.7.3 | Group controls | Send power, brightness and hue concurrently. Toggle All Lights with one press. Set a shared group level in steps of 1–10 percentage points and preserve effects. Show mixed levels, colours and power counts. |
| v0.7.4 | Synchronisation | Prioritise selected pages, track external changes independently and reject stale responses after reconnecting. |
| v0.7.5 | Partial failures | Show availability and command failures. Keep available members usable during outages and limit retries. |
| v0.7.6 | Sleep and wake | Default to 30 idle seconds. Consume wake input, refresh state and return to a configurable target, initially All Lights → Brightness. |
| v0.7.7 | Room acceptance | Test concurrent edits, group latency, rapid switching, outages, persistence, memory, long runs and earlier releases' behaviour. |
| v0.8.0-dev | Capability-aware modes | Show hue, white temperature and presets according to the selected target. Confirm segment-specific changes and undo across mixed groups. |
| v0.8.1–4 | Effects, parameters, palettes and colour | Browse controller-specific lists, inspect previews and adjust compatible colour slots. |
| v0.8.5–7 | Local scenes, segments and groups | Save local copies, assign members and adjust mixed groups. |
| v0.9.0–2 | Navigation and connectivity | Configure actions, discover advertised devices and prioritise interactive requests. |
| v0.9.3–6 | Recovery and diagnostics | Review updates, backups, reset, configuration accessibility and firmware boundaries. |
| v1.0 RC | Owner testing | Verify clean images, upgrade, recovery, mobile use and extended physical stability. |
| v1.0 | First stable release | A second owner can install, configure, use and recover a documented supported board without editing source. |

## Questions for later builds

- Can the existing WLED integration in Home Assistant handle the desired automations? Add a direct integration or MQTT only for a specific gap.
- Which actions would a first custom module need? Use a real extension to design the API. Keep the core useful without extensions.

[Acceptance tests](TESTING.md) · [Back to overview](../README.md)
