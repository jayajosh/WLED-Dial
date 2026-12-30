# WLED Dial acceptance tests

Use [the 30-step procedure](HARDWARE_TESTS.md) to sign off a release. The earlier component checks below give additional detail; run the RGB patch check in the `offline` environment.

Use one controller for the original B checks and multiple simulated endpoints for the room checks. Before an authorised live lighting test, record each light's power, brightness, effect, main segment and primary colour so you can restore them. Check whether another automation mirrors changes elsewhere.

## Before upload

| Check | Pass condition |
| --- | --- |
| Clean checkout | Without a header or NVS settings, `crowpanel` offers setup. `offline` runs preview with no networking. |
| Configured build | The same environment compiles with a local header. Build output and Git changes contain no credentials. |
| State logic | Brightness displays 0–100%; 0% means off with the last nonzero WLED level retained. Hue wraps in both directions. An input burst ends at the latest value. A delayed read cannot undo a newer edit. |
| API fixtures | An absent segment, a non-zero main segment ID, a missing colour, a timeout and malformed JSON are handled without fabricated state or unwanted writes. |

## On the CrowPanel

| ID | Action | Pass condition |
| --- | --- | --- |
| B1 | Power up with the light already on, then repeat with it off. | The first successful read matches WLED. No startup write, flash of light or forced default. |
| B2 | Display red, green and blue. From 50%, turn ten detents in each direction at 1% and 5% steps. Check both limits with a 10% step. Keep turning down past zero. Pause and turn in either direction. | Colours and direction match. The percentage steps down to 0% or up to 100%. At zero the light switches off, the arc empties and the ring goes dark. A continued downward spin stays off. A new turn after 450 ms or an immediate reversal restores the last nonzero level on the first click. |
| B3 | Press and release five times slowly. | Each press changes power once. The screen stays readable and the light remembers its brightness. |
| B4 | With an effect and palette active, swipe up, down, left and right. Try power and brightness separately. | A vertical swipe changes mode once. With one enabled controller, horizontal swipes do nothing. Mode changes alone send no update. Power and brightness preserve effect and palette. |
| B5 | Turn rapidly, stop, then pause. | The display tracks the dial throughout. The controller settles on the final value with no subsequent jump backwards. |
| B6 | Load an existing effect preset with a non-default palette, enter hue mode, then turn one detent. | Only the turn sets the actual main segment to Solid and palette 0 with the new visible primary hue. Brightness, other segments, secondary colours and white stay unchanged. Reloading the saved preset restores its original effect and palette. |
| B7 | Compare the connected label with the controller's device name. Set a new brightness from the existing WLED app. | The name matches (long names scroll). The dial reflects the new state on refresh without echoing it back. |
| B8 | Make the target unavailable. Operate the dial, change the real light independently, then reconnect. | UI stays responsive, shows lost contact and adopts the current light state. Old edits are discarded. |
| B9 | Let the dial run for 15 minutes with repeated edits and idle periods. | No reboot, progressive input lag or continuing memory decline. Only the configured WLED target receives control requests. |
| B10 | Swipe to Presets and compare with WLED. Turn rapidly then pause. | One sector per saved ID clockwise from noon, centre name matches, only the final selection recalls after 450 ms. |
| B11 | Double-tap before recall, then after recall. Repeat after a hue burst, brightness burst and press, switching pages before undo. | Pending selection cancels without a write. Otherwise one action reverses, including previous effects, colours and segment layout. A second double-tap does nothing. |
| B12 | Try red, green and blue at two brightness levels, switch pages and toggle power. | Five physical pixels match on Brightness and Hue, go dark on Presets and when off. Backlight stays fixed. |

## Web configuration

Use a test unit or arrange downtime for network changes, reset and OTA. Keep backups, addresses, names and codes private.

| ID | Action | Pass condition |
| --- | --- | --- |
| W1 | Open the dial by local name and by address shown after holding the screen. | Config menu loads locally; settings omit passwords. Back preserves edits, discard restores saved values. |
| W2 | Change display and ring limits, timeout, label, direction, step sizes and delay. Save, reconnect and power cycle. | Values persist and affect their intended controls. Sleep darkens both, a single tap wakes without a light change. |
| W3 | Try malformed IPv4, out-of-range settings and damaged backup. | No invalid record replaces working settings. |
| W4 | Hold knob through boot. Join setup, scan, save Wi-Fi and one controller. Test a failed association separately. | Setup shows “No password” and the address. Join without a key. Station uses DHCP. Open hotspot returns after about a minute offline. No startup writes. |
| W5 | Download JSON, restore after edits and review before saving. Test reset with wrong then correct code. | Password excluded; new network requires credentials. Correct reset reopens setup without reimporting a private header. |
| W6 | Try invalid code, incompatible and truncated application, then a trusted compatible OTA image. | Failed attempts keep the current slot. Valid update starts the new build and retains settings; WLED resyncs. |
| W7 | Join a new dial from iOS and Android, then set up two dials on one LAN. | Check automatic prompt or sign-in notification and manual fallback. Each 1.5-second hold shows a distinct URL and the correct numeric IP. |
| W8 | Try DHCP and a valid static profile, fail over to another SSID, and try BSSID selection. | Gateway and subnet are respected, static address is distinct from WLED, automatic addressing resumes on the DHCP profile. |
| W9 | Check visible/hidden AP, optional password, channel and AP opening modes. | AP follows saved policy. Forced recovery still works. No captive redirects on LAN. |

## All Lights preset import

Use simulated controllers for live-state writes and failure cases. Capture only request methods, paths and sanitised results.

| ID | Action | Pass condition |
| --- | --- | --- |
| P1 | Choose a saved controller, load sparse IDs with empty segments, a playlist and a macro. Import one or more named presets. | Only GETs reach the source. Unsupported rows explain the problem. Import saves only the selected lighting values on the dial. |
| P2 | Import the same name twice, edit, cancel, try a stale browser tab and remove a copy. | No silent replacements. Duplicate names get suffixes, cancellation and stale edits preserve the existing record. |
| P3 | Restart the dial, change the source preset and remove the source controller from settings. | The local copy retains the original lighting values. Removing that copy leaves the other entries intact. |
| P4 | Explicitly apply to simulated controllers with different segment IDs, counts, catalogue indexes and white/CCT support. | Only compatible targets get `/json/state` with current IDs, mapped effects/palettes, lighting values and one-time transition. No preset recall, save, delete or layout fields. Incompatible targets are reported. |
| P5 | With four local copies and two enabled lights, swipe down from All Lights → Brightness, then up. Repeat via Hue. Check custom groups and individual pages. | All Lights shows four local names and ring sectors in library order. Opening the tab never applies a preset. Individual lists stay separate and custom groups skip Presets. |
| P6 | On simulated targets, turn through both ends, reverse direction and pause. Repeat with a double-tap, swipe or library edit before the delay ends. Remove the last copy. | Only the final settled selection applies. Cancelled or replaced selections never run. The tab updates after saving and disappears when empty. |
| P7 | Simulate a delayed poll, an excluded member, a failed or incompatible destination and a disconnect. Undo the recall. | A ready member receives one translated patch. Partial confirmation is visible. Undo targets acknowledged members only. A late reply or reconnection never replays the preset. |
| P8 | Use two test controllers. On one, refuse the first state connection after `/json`, then accept. Repeat with a dropped acknowledgement after receiving the body and with a disconnect during the retry delay. | A refused connection gets one fresh attempt after 100 ms. Both controllers receive exactly one preset body. A lost acknowledgement produces partial feedback without a second POST. A changed Wi-Fi session prevents the delayed write. |

## Controllers, navigation and groups · `room`

Use at least two distinct WLED endpoints for navigation and three for overlapping groups. Keep tests that send light changes on simulated controllers unless live writes are explicitly authorised.

| ID | Action | Pass condition |
| --- | --- | --- |
| R1 | Upgrade from a v0.6 configuration with a main controller and shortcuts. Restart again. | All saved controllers are enabled and included in All Lights. Wi-Fi, AP policy, custom names, controls, timeout and the local preset library survive. No startup writes. |
| R2 | Test IPv4, DNS and `.local` addresses, a name override, two spellings of one host and an IP alias. | Tests read state and name only. Duplicate addresses cannot be saved. An alias discovered at runtime cannot become a second writable controller. |
| R3 | Enable two controllers. Swipe both ways through the ends, while turning and while a preset is highlighted. Disable all but one. | Smooth movement, one page per gesture, wrapping, correct name and position, compatible mode retention. Delayed edits stay with the original controller. Unsent preset recall cancels. One controller hides navigation. |
| R4 | Create two overlapping groups. Exclude one device from All Lights, disable another, move a group between devices, save and restart. Remove a controller and reuse its slot. | Group order, membership and exclusions persist. Disabled devices receive no automatic reads or edits. Reused IDs gain no old membership. Browser preset application respects the same All Lights selection. |
| R5 | On simulated endpoints, turn in Brightness and Hue, press with mixed power, undo, drop a reply and disconnect one device. | Once per eligible destination, correct segment IDs and white bytes, shared brightness with effects preserved, undo confined to the original target. Available members keep working. Recovery reads current state and discards stale commands. |
| R6 | Import older backups with a step of 12 and either former group mode. Save and reload. Set two lights to 20% and 80%. Turn up once in All Lights and repeat on a custom group. | The saved step is 5%. Both lights go from a displayed average of 50% to 55% together. Brightness patches contain only `bri` and notification suppression. A 1% or 10% step survives reload unchanged. |
| R7 | Mix powered-on, off, colourless and offline members. Check both modes, then press All Lights twice. Repeat on a custom group. | The average uses powered-on online members. Power counts and mixed-level or mixed-colour labels are independent. Hue shows a split swatch and skips off or unsupported members. All Lights sends off to every online member, then on to every member. Each press uses `tt:0` for that change only. Custom groups still turn a mixed group on first. |
| R8 | Dispatch edits to eight simulated endpoints, delay one reply, continue turning, undo, test both directions at the limits, then repeat with power and hue. Press repeatedly before one power reply arrives. | Ready requests can be dispatched before receiving any write reply. A slow member receives the latest consecutive power target. Undo restores the previous press or the individual levels before a turn that reaches a limit and reverses. |
| R9 | Press All Lights during a short state poll, then during a poll lasting more than 80 ms. Start with both lights off and check four rapid presses. | A short poll finishes before the group sends together. At 80 ms from poll start the other members can proceed. Both lights report on, off, on, off. Record request times separately from visible LED timing. |
| R10 | Simulate a missed status read, lost power reply, failed recheck and Wi-Fi loss. Test both an applied and a missed power change. | A valid inline state needs no immediate GET. An uncertain result gets a fresh read. Only a confirmed mismatch for the current action within two seconds permits one correction. A newer press wins and a queued brightness turn follows power-on. No replay after disconnection. |
| R11 | With one light on and one off, turn up in All Lights and a custom group. Undo. Clear **Include switched-off lights in brightness changes**, save and repeat. Then switch both off and turn. | By default both reach the shared level. Undo restores individual levels and power. With the option cleared only the on member adjusts. Both options wake a fully off group at its remembered average. |
| R12 | Delay or drop the second controller's first poll. Then drop a brightness acknowledgement with both online. Repeat with a failed state recheck. | No partial count during initial connection or a single missed reply. A fresh read restores actual state without repeating the turn. A failed recheck shows **1/2 online** until the member recovers. |
| R13 | Drop a wake command and turn again before the recheck. Separately, queue a wake, a hue edit and a turn down to zero before any reply. | The newer unsent turn reaches the controller with power-on and its target level. In the second case the hue edit stays between wake and power-off. |
| R14 | Change one simulated controller externally. Switch to its page with a sample aged 1–2 s. Reconnect twice and deliver a late reply. | The selected controller gets a priority GET. Other values remain independent. No echo or stale overwrite. |
| R15 | Miss a brightness command and report the old level during recovery. Repeat with the requested level. | Only a mismatch shows an unconfirmed edit for four seconds. Availability still counts the responsive controller. |
| R16 | Sleep from each mode and wake by touch, swipe, press and continuous rotation. Repeat during a poll and across timer wrap. | The first gesture wakes only. A poll begun before wake cannot enable editing. Fresh state appears without a write. After a 360 ms pause new input works. |
| R17 | Save a wake page and mode, reorder pages, reload, disable and remove the page. Import an older backup. | Selection follows the page ID. A missing target falls back to All Lights or the first available page. Unsupported modes show Brightness. Older backups default to All Lights → Brightness. |
| R18 | Run the eight-controller simulation for 900 seconds of simulated time. Separately monitor hardware for 15 minutes, reading `/controllers` and serial memory reports. | No unexpected edits, stale replies, continuing memory loss or reboots. Record outages and distinguish idle monitoring from active hardware testing. |

## Capability-aware modes

| ID | Check | Expected |
| --- | --- | --- |
| T1 | Switch among RGB-only, white-only and RGB+tunable-white targets. Try both vertical directions and empty preset lists. | Hue needs usable RGB. White Temp needs explicit CCT support and a 0–255 value. A placeholder `cct` alone never enables it. Empty lists are skipped. Navigation sends no edits. |
| T2 | Set two compatible members to different balances. Include an RGB-only member and an off member. Turn, reverse and undo. | The warm-to-cool arc and mixed label show the average. Each click moves five percentage points. Only compatible powered-on members get their own segment ID and `cct`, with notifications suppressed. Undo restores separate values. |
| T3 | Remove temperature support during a poll with an edit queued. Try Temperature as a wake target. | No queued temperature write or undo reaches a replacement segment. Unsupported targets show Brightness. Waking sends no lighting commands. |

## Recording evidence

Record the exact environment, build result, upload result, boot evidence and test IDs passed or pending. For a failure, include the initial state, action, expected result, actual result and a short sanitised log if relevant. Restore the original light settings after testing.
