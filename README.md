# WLED Dial

A physical controller for WLED lights using the Elecrow CrowPanel 1.28″ rotary display. Turn the dial to adjust lights, press to toggle power, swipe vertically to change mode and swipe horizontally to change the selected controller or group.

**Current target · v0.7.7 — Room acceptance testing**

The `room` firmware talks directly to up to eight WLED controllers. Its built-in settings menu follows the WLED 16.0.1 Config layout. The page and controls run locally without internet access. The default `crowpanel` build keeps the knob on a single controller.

## Setup and settings

1. **Already paired?** Hold the touchscreen for 1.5 seconds. Open the displayed `http://dial-xxxxxx.local/` URL on the same network, or use the numeric address if your phone does not support mDNS. Each dial has its own stable six-digit hexadecimal suffix.
2. **New dial?** Join the **WLED-Dial-XXXXXX** shown on the dial. No password is required by default. Accept the phone's sign-in prompt or open [192.168.4.1](http://192.168.4.1/) manually. Stay connected if the phone reports no internet. In **WiFi & Network**, select your 2.4 GHz network and enter its password. Tap **Back → WLED Controllers → + Add controller**, enter a controller IPv4 address or hostname, then **Save & Restart** to save both pages. Rejoin your usual Wi-Fi.
3. **Recovery:** Hold the knob through the startup colour check to force a visible, open setup hotspot for this boot, overriding custom AP settings. By default the hotspot also starts if the dial cannot obtain an address within a minute of boot. It closes after Wi-Fi recovers and setup clients disconnect. An unreachable light alone does not trigger it.

**Wireless network:** Leave the dial's Static IP at `0.0.0.0` for DHCP. For a static address, enter an unused dial IP, gateway and subnet mask. The WLED controller needs a different IP. An optional BSSID pins the connection to one access point. Use **+** to add up to four distinct networks in total. Switching networks does not change the configured WLED controller.

**Configure Access Point:** Set the setup network name, visibility, optional password (8–63 bytes; clear for open) and channel. When both interfaces are active, the station's channel takes precedence. Choose no connection after boot, disconnected (including later outages), always, never or temporary (five minutes after opening on failed boot, extended while clients remain). An empty AP name disables automatic setup. When no station SSID is saved the dial uses AP-only setup. The maintenance code still protects reset and OTA.

| Menu | What it controls |
| --- | --- |
| WiFi & Network | Wi-Fi profiles, DHCP/static IP and access point. |
| WLED Controllers | Add, test, name, enable or remove controllers. Choose All Lights membership, create groups and arrange pages. |
| All Lights Presets | Import, edit, remove or explicitly apply local copies. Changes to this library save separately, without restarting the dial. |
| LED & Hardware | Screen 5–100%, RGB ring 0–100%, idle timeout 0–3600 seconds (default 30). Zero disables sleep. Choose the wake page and mode. |
| Rotary Controls | Brightness step 1–10% per click (default 5%), whether off lights join mixed-group adjustments, hue step 1–45°, reverse direction and preset delay 100–3000 ms. |
| Security & Updates | Download a JSON backup, import for review, reset dial settings or install a compatible CrowPanel application image. |

**Go to WLED** opens a single enabled controller directly. With multiple controllers it shows a list of names and addresses. The link is hidden while no controllers are enabled.

Back keeps unsaved edits on the page. Save applies all edits together and restarts the dial. Settings persist in ESP32 NVS. Leave a masked password untouched to keep it. Clearing it selects an open network. Backups omit all passwords but contain network and device details; keep them private. On restore, re-enter any passwords not already saved on this dial.

Like WLED, normal configuration is always available over local HTTP to devices on your network. Use a trusted network. For OTA and factory reset, hold the screen for 1.5 seconds and enter the maintenance code shown for this boot. Factory reset returns the dial to setup without changing WLED or its presets. See [build and update instructions](docs/BUILD.md).

## Controllers and groups

**Upgrading from v0.6:** The first boot converts the main controller and all saved browser shortcuts into enabled controllers in their existing order. All start in **All Lights**. Wi-Fi profiles, dial settings and the separate local preset library stay in place. The settings page can also import a v0.6 backup. Check membership before making a group adjustment.

1. Open **WLED Controllers**. Use **+ Add controller** for a bare IPv4 address, DNS hostname or `.local` name. **Test** asks the connected dial to read WLED state and its name. It works before saving the address and leaves the lights unchanged. Blank custom names follow WLED; custom labels apply only to this dial.
2. Clear **Enabled** to pause a controller and retain its group assignments. Clear **In All Lights** to exclude it from the automatic group and browser preset application while keeping it available individually and in custom groups.
3. Choose **+ Add group**, give it a name and select members. Up to eight custom groups can share controllers. Removing a controller also removes it from its groups; the confirmation lists groups that would become empty and be removed.
4. Use **↑ / ↓** to arrange All Lights, individual devices and groups together. Tap **Save & Restart**. The first available page opens in Brightness. A single enabled controller gets a single page with no position indicator. Groups with no enabled members are hidden.

### Using group controls

Choose **Rotary Controls → Brightness step** and **Save & Restart**. Each click changes the displayed brightness by 1–10 percentage points. This applies to individual controllers, All Lights and custom groups. Older settings convert automatically: the previous default of 12 out of 255 becomes 5%.

**All Lights power:** If any included light is on, press once to turn all of them off. When all are off, press once to turn them all on. The dial sends the same power command to every online member concurrently and skips fading for that press. Each controller keeps its saved transition time and brightness.

If you press several times quickly, a busy controller gets the latest pending power setting. The dial checks an uncertain result before sending a correction. Timing can still vary with Wi-Fi and controller load. A controller that stays unreachable misses the change and keeps its own state when it reconnects.

**Turning from off:** In Brightness, turn down to **0%** to switch off. The ring goes dark. Continuing down keeps the lights off. After a pause of 450 ms, the first click in either direction restores the previous nonzero level. You can also reverse direction immediately. Further clicks adjust the level as usual.

**Group brightness:** A turn sets one shared level from the displayed average. For example, two lights at **20% and 80%** show **50%**. With a 5% step, one click up sets **both to 55%**. A second click sets both to 60%.

- **Brightness** shows the average of the online lights that are on. **MIXED LEVELS** means their levels differ. If all are off, the dial shows **0%** and the first click resumes their remembered average. Brightness edits preserve effects, palettes and colours.
- **Rotary Controls → Group controls → Include switched-off lights in brightness changes** is enabled by default. When only some lights are on, a turn to a positive level brings the rest on at that level. Uncheck it and choose **Save & Restart** to adjust only lights already on in mixed groups. Both options wake a fully off group. The setting applies to All Lights and custom groups.
- **Hue** shows a split swatch and **MIXED COLOUR** when primary colours differ. The first turn starts from the indicated hue and sends one common hue to compatible lights. Each uses its own main segment and retains its white channel. Manual hue selection switches that segment to Solid and the default palette.
- **Power** shows the number on when power differs, for example **1/2 ON**. Custom groups retain their own button behaviour: a press turns on the remaining members, or turns the group off if all available members are on.
- **Availability** shows how many members are reachable. For example, **1/2 online** means the dial can reach only one controller. It rechecks a missed state read or a missing power, brightness or colour reply before reporting a dropout. The dial skips duplicate destinations. A double-tap on the same group undoes the last action using each member's previous values.

### All Lights → Presets

From All Lights → Brightness, **swipe down once** to see the presets stored on the dial. The tab appears when the library has at least one copy. Turn to highlight a name, then pause for the selection delay (default 450 ms) to apply it to compatible online members. Opening the tab leaves lights unchanged. Swipe away or double-tap before the delay expires to cancel.

The tab updates when you save changes to the library. Numbers indicate positions in library order. The dial translates the lighting values for each controller using its own segment IDs, effects and palettes. **1/2 APPLIED** means one of two included members acknowledged the change. Double-tap after recall to undo on the members that acknowledged it.

If a controller refuses the connection before receiving the preset, the dial waits 100 ms and tries to connect once more. A missing acknowledgement after sending never causes a second application.

## Import an All Lights preset

1. On the same LAN as the dial and controllers, open **All Lights Presets → Import from Device**.
2. Choose a saved controller and tap **Load presets**. Select one or more names, then **Import selected**. Disabled entries explain why they cannot be copied.
3. Find the copies under **On this dial**. Use **Edit** to change the name or lighting values, or **Remove** to delete a local copy. Reimporting an existing name adds a numbered copy. Edits and removal require confirmation.

The browser reads `/presets.json` and the controller's JSON catalogue directly. The dial stores the lighting values in its own flash, independent of the original controller and preset number. Importing, editing and removing never change the lights. The library holds up to 250 entries within 96 KiB. It survives reboots, controller changes and ordinary firmware updates. The settings backup covers configuration only; factory reset also clears the local library.

**Apply to All Lights** is a separate, confirmed action in the browser. It targets enabled controllers included in All Lights. Excluded devices can still supply presets. Each destination receives a live lighting change only if compatible. Effect and palette names are matched against its catalogue. One uniform look applies to every active segment; distinct layers require an equal number of active segments and map in order. Segment IDs come from the destination. LED counts, boundaries and layout are never copied. The page reports skipped or unreachable controllers.

Copies can include power, master and segment brightness, three RGB/RGBW colours, colour temperature, effect, palette, speed, intensity, custom controls and transition duration. Transitions apply once. Playlists, macros, preset references, individual pixel data, unresolved effects or palettes and unsupported commands are flagged.

## Dial controls

| Input | Expected behaviour |
| --- | --- |
| Turn clockwise or anticlockwise | Adjust brightness, switch off at 0%, or start a new turn to resume. In colour mode, move around the hue wheel. |
| Press once | Switch the light on or off once, preserving its last brightness. |
| Swipe up or down | Cycle Brightness → Hue → Presets, or reverse the order. Custom groups and All Lights with an empty library skip Presets. Targets without a usable colour segment skip Hue. |
| Turn on Presets | Browse local copies on All Lights or numbered presets on an individual light. Pause to recall the highlighted preset (default 450 ms). |
| Double-tap the screen | Cancel a pending selection or undo the last dial action once on the same controller or group. |
| Swipe left or right | Next or previous target, wrapping at either end. Keep a compatible mode, falling back to Brightness. |
| Change the light from another client | Refresh the dial without sending the change back. |

The screen briefly shows labelled RGB patches at boot, then starts in brightness mode. A hue turn leaves switched-off lights off. The five physical LEDs show the main primary colour scaled by master brightness and the ring limit (default 50%), with white mixed into RGB. They go dark on Presets, while disconnected, asleep or off, or if colour is unavailable. They do not animate effects. Screen brightness is independent of WLED.

**Individual presets:** The dial reads `/presets.json` after sync and about once a minute. The lowest saved ID uses the segment just left of the 12 o’clock gap, or the top tick if present. Remaining IDs follow clockwise in numerical order, skipping gaps. Long names scroll. If no preset is active, the first name is a preview; turn clockwise to select it. Swiping away before the pause ends cancels selection.

**Display sleep:** After 30 idle seconds by default, the backlight and ring turn off. Wi-Fi and state polling continue. Touch, press or turn to wake. The dial consumes that input and the rest of a continuous spin or touch. Pause for 360 ms after releasing or stopping before making an edit. Each target needs a fresh state read before it accepts changes.

**LED & Hardware → Sleep** defaults to **All Lights → Brightness**. Choose a different page and mode, then save and restart. The choice follows the page when reordered. If the page is unavailable, the dial uses All Lights or the first available page. Unsupported modes fall back to Brightness. Waking on Presets does not apply a preset.

**Undo** groups turns less than 450 ms apart. It works across modes on the same target. Return to that target to undo after a horizontal swipe. Waking clears the last undo selection. A disconnect clears that controller's pending edits and undo history. Hue undo restores the previous colour, effect and palette. Before preset recall, the dial reads the current light settings so undo can restore brightness, power and segments, including unsaved edits. A previous playlist restarts from the beginning.

**Turning in colour mode** sets the actual main segment to Solid (`fx:0`) with the default palette (`pal:0`) in the same request as its primary RGB colour. This makes the chosen hue visible even if an effect was masking it. The dial preserves master brightness, the primary white channel, secondary colours and other segments. Power and brightness edits leave effects and palettes alone. Saved presets are never edited or deleted.

When connected, the label shows the custom name or the device name from `GET /json/info`. Long names scroll. The dial checks the name after connecting and about once a minute, using the address until a valid name is available.

With complete settings, the dial reads `/json/state` before accepting edits. It sends explicit power, master brightness or main-segment primary colour patches, then reads back the result. It schedules idle polls every two seconds on the selected page and every six seconds for other controllers. A lost connection shows **STALE** with the last confirmed state, or **UNREACHABLE** before the first good read. Reconnecting starts with a fresh read; disconnected input is discarded. If two enabled addresses resolve to one IP, the second is marked **DUPLICATE** and blocked from editing.

Changing pages prioritises a state read when the selected controller's sample is at least one second old. **UNCONFIRMED** appears for four seconds if an edit could not be verified. Groups show the affected count alongside availability. A controller can be online even if its latest read shows a different value. Check the display before repeating an edit. Other ready members remain usable.

## Development

Use PlatformIO with the Arduino framework for ESP32-S3. Build the multi-controller firmware with `pio run -e room`. The default `pio run -e crowpanel` targets the first enabled controller only. Follow the [Windows build guide](docs/BUILD.md) for the full path, offline C++/LVGL tests and bench instructions. See the [hardware notes](docs/HARDWARE.md) for the reference board.

Use `pio run -e offline` for a network-free preview. The regular build needs no local header. A populated `include/config.local.h` can seed an upgrade from v0.5 on first boot only. Keep such builds private.

## Project notes

- [Version goals](docs/ROADMAP.md) covers the current scope and possible later releases.
- [Bench tests](docs/TESTING.md) defines what to check on the board and in WLED.
- [Change log](CHANGELOG.md) records delivered changes.
- [WLED JSON API](https://kno.wled.ge/interfaces/json-api/) describes the state endpoint and fields used by the dial.
