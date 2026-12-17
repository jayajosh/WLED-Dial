# Change log

## Unreleased

- Moved the main controller, custom name and additional links to **WLED Controllers** on the settings homepage.

- Open first-time setup hotspot with a unique per-dial name, captive DNS and phone sign-in redirects. Each dial advertises its own local URL and shows it with its IP on a 1.5-second hold.
- WLED-style Wi-Fi profiles, optional BSSID, DHCP or static addressing and configurable AP name, visibility, password, channel and opening policy. Hardware recovery remains password-free.

- **Go to WLED** opens the only saved address directly or lists controllers when more than one is saved. Additional shortcuts are stored with settings and included in backups.

- v0.6.0–0.6.2: ESP32-hosted WLED-style Config menu, persistent settings, Wi-Fi scan and recovery hotspot, local name discovery, single controller address and custom label.
- v0.6.3–0.6.4: Independent screen and ring limits, sleep timeout, rotary step sizes and direction, configurable preset delay.
- v0.6.5–0.6.6: Password-free backup and restore, factory defaults and manual OTA with an on-dial maintenance code.
- Added the `offline` preview build. The regular build uses first-boot setup or migrates a populated private header once.

- Keep the original preset layout and map the first selection to the top tick or the segment immediately left of noon.

- v0.5.5: Browse the controller's saved presets in numerical order with a segmented display and centred name. Pause for 450 ms to recall.
- Double-tap any page to cancel a selection or undo the last dial action, including a preset recall.
- The five physical LEDs follow primary colour at half master brightness on Brightness and Hue.
- Scan all Wi-Fi channels by signal strength, retry DHCP after 10 seconds and restart the station after 30 seconds offline, including repeated association failures.

- Manual hue turns now select Solid and the default palette together with the main segment's primary colour, without changing saved presets. Power, brightness and swipes preserve effects.
- The connected dial now shows the WLED device name, with scrolling for long names and a fallback if metadata is unavailable.
- Keep Wi-Fi awake and recover from a stalled DHCP lease request by retrying DHCP before rejoining Wi-Fi. Serial diagnostics distinguish association, DHCP, state sync and device-name receipt.
- Added a pinned CrowPanel PlatformIO target, RGB565 display check and LVGL brightness and hue controls with offline preview.
- Added single-target WLED reads, coalesced edits, RGBW preservation, reconciliation and stale-state recovery in a separate network task.
- Added host tests for the firmware input and state logic, JSON fixtures and software-rendered display.
- Documented the first single-device build, Windows setup, board reference and acceptance checks.
- Added a read-only WLED state check for use before connecting the dial.

Firmware v0.6.6 is awaiting full bench sign-off.
