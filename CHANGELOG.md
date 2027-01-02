# Change log

## Unreleased

- Added a 35-second WLED Dial trailer to the project site with a clickable preview in the GitHub README.
- Linked the USB installer from the GitHub README and project site. Manual Pages deployments now include the isolated release candidate by default.
- Pinned LovyanGFX 1.2.26 to its upstream commit so fresh builds can still fetch the display library.
- Added a Web Serial installer for the 1.28″ CrowPanel with board checks, a private flash backup, a settings-preserving update and a separately confirmed full erase. Pages can optionally host the isolated room build and bundled USB tools.
- Cropped the boot artwork to the face and colour ring. The dial draws it at native resolution before turning on the backlight.
- Defaulted to Brightness → Colour or Palette → Presets. Added optional page checkboxes and an ordered Palette Presets list under Rotary Controls. Palette recalls preserve the current effect, brightness and colour slots.
- Opening WLED Controllers now scans for advertised WLED devices, with hostnames, duplicate checks, rescan and manual entry. Adding and saving remain explicit.
- Added controller-specific effect and palette browsing, parameter controls, segment selection, colour slots, relative levels, hidden pages and configurable input actions.
- Added scene capture, duplication, ordering, assignments, brightness overrides and separate scene backups. Added mDNS discovery, diagnostics, OTA header checks, upload progress and physical recovery reset.
- Added owner acceptance instructions, a two-light browser simulation and isolated image packaging. Hardware acceptance remains open.

- v0.8.0-dev: Added White Temp for main segments advertising tunable white, including group averages, undo, reverse direction and wake selection. Connected pages skip empty preset lists and unsupported modes. RGB-only targets ignore placeholder temperature values.
- v0.7.7: Added room acceptance checks for eight controllers, 15 simulated minutes, timer wraparound, outages, rapid switching, wake and delayed responses.
- v0.7.6: Added wake page and mode in LED & Hardware. Waking consumes the gesture, clears the undo selection and refreshes the target before editing. Default: All Lights → Brightness.
- v0.7.5: Show unconfirmed edits for four seconds with group availability. Each member uses its own readback; reachable lights stay usable.
- v0.7.4: Prioritise state reads on page changes when the cached sample is at least one second old. Reject stale replies across reconnects and require a new poll after wake.
- The display and ring now default to sleeping after 30 seconds of inactivity. Existing saved timeouts are preserved, including 0 for always awake.
- v0.7.3: Fixed intermittent All Lights preset misses when a controller refused the connection after its capability check. The dial waits 100 ms and opens one fresh connection only if it hasn't sent the preset body.
- v0.7.3: All Lights now has a Presets tab whenever the dial holds local copies. Swipe down from Brightness, turn to select and pause to apply. Web edits refresh the menu without a restart. The dial maps each copy to compatible members, shows partial results and supports cancellation and undo.
- v0.7.3: Turning brightness down to 0% switches off. A new turn in either direction resumes the last nonzero brightness. A fully off group resumes its remembered average. **Rotary Controls → Group controls** now lets you choose whether off members join a mixed group's brightness changes (enabled by default).
- Prevented premature partial online counts during initial connection and after a single missed brightness, colour or power reply. The dial checks the controller's state before marking it offline.
- v0.7.3: Set **Brightness step** to 1–10% per click in Rotary Controls. The default is 5%. Older settings and backups convert automatically. All Lights and custom groups now overwrite differing levels with a shared brightness based on the displayed average. Removed Relative mode.
- All Lights now works as a master switch: if any light is on, a press turns all off. Otherwise it turns all on. The dial sends one explicit target to every ready member concurrently and skips the fade for that press only.
- Fixed rapid All Lights presses leaving lights out of sync after a missed status read. Power requests send their headers and body together, ask WLED to confirm the result in the reply and keep only the latest consecutive unsent press per controller. A brief connection failure triggers a state check before any correction.
- Group brightness preserves effects and palettes. The display distinguishes mixed power, levels and colours, with a split swatch for differing colours. Undo preserves each member's starting level through a turn that reaches a brightness limit and reverses.

- v0.7.0: The `room` firmware supports up to eight enabled or disabled WLED controllers, IPv4 and hostname addresses, read-only tests, automatic names, overrides and duplicate checks. v0.6 controllers and shortcuts migrate as enabled devices. The default `crowpanel` profile retains single-target operation.
- v0.7.1: Swipe left and right through ordered pages with wraparound, position indicators and a short transition. The dial retains compatible modes and hides navigation for one enabled controller.
- v0.7.2: Added up to eight overlapping groups, automatic All Lights membership with exclusions, and combined device/group ordering. Physical group actions use per-device state and deduplicate destinations. Browser preset application honours enabled status and All Lights membership.

- Added **All Lights Presets → Import from Device**. Select one or more saved WLED looks, review translation issues and keep independent, editable copies in the dial's flash. Imports use read-only WLED requests and duplicate names get numbered copies.
- Added explicit web application of imported lighting values to compatible saved controllers using their own segment IDs, effect and palette catalogues. No source preset IDs, LED geometry or playlist commands are replayed.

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
