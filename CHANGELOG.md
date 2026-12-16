# Change log

## Unreleased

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

Firmware v0.5.5 is awaiting physical control checks.
