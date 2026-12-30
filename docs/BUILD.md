# Build and bench guide

Run the commands from the project root in **Windows PowerShell**. The existing PlatformIO installation includes Python. A global `pio` command is optional.

## 1. Check the PC and the serial port

```powershell
$scripts = Join-Path $env:USERPROFILE ".platformio\penv\Scripts"
$pio = Join-Path $scripts "platformio.exe"
$python = Join-Path $scripts "python.exe"
$env:PYTHONUTF8 = "1"
git --version
& $pio --version
& $pio device list
```

If you installed PlatformIO elsewhere, use `Get-Command platformio, pio -ErrorAction SilentlyContinue` to locate it. Unplug and reconnect the dial if the list contains several similar devices. The port may change after reset.

## 2. Prepare local settings

For production use `room` without a local header and use [web setup](../README.md#setup-and-settings). `crowpanel` remains the single-target default. For a radio-free preview use `& $python -X utf8 -m platformio run -e offline`; this profile ignores stored settings and local credentials.

`& $python -X utf8 tools/package.py` builds `room` from a temporary public source copy, reads the image offsets from PlatformIO, verifies the application partition, boot header, merged slices and embedded scripts, then writes an ignored `release/v…/` directory. The firmware version comes from `src/version.h`. The package contains a USB factory image and an OTA application. Use the substitution `{version}` in guide filenames as the version without the leading v. Run `& $python tools/preview.py` to generate a synthetic browser fixture at `.pio/preview/index.html`.

Optional format 3 keys include `groupRelative` (default false, independent of legacy `relative`), `hidden` on pages, `colourStep`, `favourites`, `hiddenNames`, `advanced`, `pressAction`, `tapAction`, `dimAfter`, `accelerate`, `invertSwipe`, `startAtWake` and `rememberPage`. Existing settings default to the previous input mappings.

Connected builds default to Brightness, Colour or Palette, then Presets. The optional format 3 key `palettePage` selects the middle page (0 Colour by default, 1 Palette). `wakePage` is a configured target ID and `wakeMode` is 0 Brightness, 1 middle page or 2 Presets. Both default to zero. Legacy Temperature wake falls back to Brightness when the page is disabled.

Rotary Controls saves unchecked-by-default options in `extraPages`: `q` Palette Presets, `x` the alternative middle page, `t` temperature, `s` scenes, `e` effects, `a` parameters, `c` colour slots and `g` segments. These appear in that order after Presets when supported. Legacy `modeOrder` and `advanced` do not enable any pages. `palettePresets` stores up to 512 bytes of exact names separated by `|`; an empty list shows all visible palettes. Changes use the existing selection delay and palette-only WLED patch. No extra build flag is required.

Existing timeouts survive; fresh setups use 30 seconds. Serial reports `Display: asleep` and `Display: awake` on transitions. Monitor `Free heap` and `PSRAM` once per minute alongside the read-only `/controllers` status during acceptance testing.

The v0.8 development build stores Temperature wake in flash as mode 0 plus an optional `wakeTemperature` flag so v0.7.7 can still load the record and wake to Brightness. Web backups use mode 3; select Brightness before exporting a backup for v0.7.7. White Temp requires the main segment's `lc` bit 2 (mask 4) and a valid byte `cct`. Check `/json/state` on the controller before testing.

Both connected builds use the same storage. On first upgrade the firmware reads the v0.6 `config` string and converts every controller and shortcut to an enabled member of All Lights. It commits the new `room` blob before retiring the old key. The local preset library is separate.

The revised v0.7.3 firmware uses settings format 3. **Rotary Controls → Brightness step** stores whole percentage points per detent (1–10, default 5). Formats 1 and 2 stored raw WLED units. Loading those settings or importing an older backup rounds the step to the nearest percentage point and limits it to 1–10. The former `relative` preference has no effect. A format 2 `room` record is converted in memory and stays intact until a save. Download a password-free backup before upgrading if you may revert: earlier builds cannot read format 3.

The optional `wakeGroup` boolean defaults to true in existing settings and backups. **Rotary Controls → Group controls** can restrict mixed-group brightness adjustments to lights already on. With either setting, a new brightness turn wakes a fully off group. WLED retains a nonzero `bri` while off; the display uses `on:false` to show 0%. Turning through zero sends power and the remembered level together.

Optional migration from v0.5: the connected builds can seed an empty dial configuration once from the private header. An existing NVS record takes precedence, including after factory reset. Reset writes defaults without a whole-chip erase. A binary built with the private header still contains those initial settings; use a clean build without that header for distribution.

```powershell
if (-not (Test-Path .\include\config.local.h)) {
    Copy-Item .\include\config.example.h .\include\config.local.h
}
git check-ignore -v include/config.local.h
git ls-files -- include/config.local.h
```

The ignore check should show a matching rule. The tracked-file check should print nothing. Edit the local header directly in your editor. Supply the SSID, password and the bare IPv4 address of the WLED controller. Escape embedded quotes and backslashes as C++ string literals. Keep credentials out of command lines and build flags.

## 3. Test the reader and optionally check WLED

Run the offline tests with the Python executable from step 1. These tests use simulated HTTP responses and require no Wi-Fi or USB connection.

```powershell
& $python -m unittest discover -s tests -v
```

This check works before any firmware is written. Run it from a PC with access to the controller's network.

```powershell
$wled = Read-Host "WLED IPv4 address"
& $python .\tools\check_wled.py $wled
```

The helper makes one direct `GET /json/state` request, follows no redirects and prints only the power state, brightness and main segment summary. A successful read confirms the PC can reach a compatible state endpoint. Check the dial's own Wi-Fi connection separately.

The paired firmware also reads `/json/info` for the device label. A failed name lookup leaves state controls usable. For the colour bench check, note the active effect and palette before turning: only a manual hue edit switches the main segment to Solid and the default palette.

On serial, `Wi-Fi: associated` means the radio joined the access point. Look separately for `Wi-Fi: DHCP ready`, `WLED: synced` and `WLED: device name received`. The paired firmware scans all channels for the strongest matching access point, keeps the radio awake, retries DHCP after 10 seconds of association without an address and restarts the Wi-Fi station after 30 seconds offline. If this repeats, check the dial's lease on the router.

## 4. Build the firmware and run host checks

The first build downloads the pinned platform, toolchain and libraries. LovyanGFX 1.2.26 comes from the upstream GitHub commit because the PlatformIO registry no longer lists that version. Subsequent builds can use the local cache. Run from the project root:

```powershell
$target = "room"
& $python -X utf8 -m platformio run -e room -e crowpanel -e offline
```

Check for `SUCCESS`, the RAM/flash report and `.pio\build\room\firmware.bin`. This command builds only. `-X utf8` also works when the PowerShell output encoding cannot print PlatformIO's dependency tree. `room` inherits the `crowpanel` board settings. Use `-e room` explicitly for USB uploads with controller navigation.

| Setting | `crowpanel` |
| --- | --- |
| Platform and board profile | `platformio/espressif32@6.12.0`, `esp32-s3-devkitc-1` |
| Framework | Arduino-ESP32 2.0.17 (`3.20017.241212+sha.dcc1105b`), channel-based LEDC |
| Display, LEDs and JSON | LovyanGFX 1.2.26, LVGL 9.1.0, Adafruit NeoPixel 1.16.0, ArduinoJson 7.4.2 |
| Flash and PSRAM | 16 MB QIO, `default_16MB.csv`, `qio_opi`, octal PSRAM, `BOARD_HAS_PSRAM` |
| USB | Hardware CDC/JTAG (`ARDUINO_USB_MODE=1`), `ARDUINO_USB_CDC_ON_BOOT=1`, 115200 baud |

For v0.5.5 look for `WLED: N presets received` after sync. The list has a 2 MiB PSRAM buffer (32 KiB fallback). A failed list read leaves power, brightness and hue available.

The generic profile name may still say N8/no PSRAM. Verify the actual flash and PSRAM totals at boot. One 24-row DMA-capable RGB565 strip is reused after each completed transfer.

### Portable firmware tests

After the first build, run the C++ controls, WLED fixtures and software-rendered 240 × 240 LVGL tests. They use the libraries under `.pio\libdeps\crowpanel` and run without USB, credentials or a live controller. With Zig 0.14.1 on `PATH`, run `& $python tools/test_firmware.py`. Alternatively, install the compiler into a temporary directory:

```powershell
$compiler = Join-Path $env:LOCALAPPDATA "Temp\opencode\dial-compiler"
if (-not (Test-Path (Join-Path $compiler "ziglang\zig.exe"))) {
    & $python -m pip install --no-deps --target $compiler ziglang==0.14.1
}
& $python tools/test_firmware.py --zig (Join-Path $compiler "ziglang\zig.exe")
```

The host tests use the same input, light, room, JSON, library validation and rendering code as the board. They exercise settings migration, all ten brightness steps, delayed replies, overlapping groups, aliases, navigation and outages. `tests/groups.cpp` dispatches changes to eight simulated endpoints before accepting any replies, checks shared brightness and master power, and verifies each device's readback and undo. The display suite checks percentage changes, mixed-level and power labels and the split colour swatch. Host tests cannot verify electrical signals, SPI byte order, Wi-Fi timing or a physical light.

The room firmware allows one outstanding job per enabled controller, up to eight. Idle polls and metadata normally use at most two workers. The dial reserves internal memory for Wi-Fi, TCP and settings; `WLED: limited to N parallel requests` reports reduced capacity if it cannot start all workers.

For All Lights power, an existing poll gets up to 80 ms from its start to finish before the other members proceed. The worker sends the complete `POST /json/state` in one TCP write and requests state in the response (`v:true`). A quick connection refusal allows one more connection attempt before sending. An acknowledgement without state falls back to a delayed GET.

Power, brightness and colour commands use the same single-write transport. On a quick connection failure the state reader can make one fresh connection. If the first state read fails, the dial keeps the controller in **Connecting** for one more state check after 100 ms. An online controller gets the same recheck after a missed state read or unconfirmed power, brightness or colour command. The group shows a partial count once initial checks finish and at least one member remains unreachable.

`WLED: edit unconfirmed` or `WLED: master power unconfirmed` means the dial could not verify the response. Only an All Lights master press with a fresh mismatch within two seconds can trigger one corrective power command. A newer press supersedes the previous target. A missed turn is never repeated automatically. If the user kept turning, the latest unsent brightness can include power-on if the fresh read shows the light is still off. A failed recheck, changed address or Wi-Fi disconnect discards pending edits for the affected controller.

Run the browser-side controller settings, preset translation, request and USB installer tests with Node.js 22 or newer (no package installation):

```powershell
node --test tests/controllers.test.js tests/preset_import.test.js tests/installer.test.js
```

## 5. USB upload

Close existing serial sessions. Confirm that the latest build passed and the selected port belongs to the intended board. Keep a known way to restore the original example.

```powershell
& $pio device list
$port = Read-Host "Confirmed CrowPanel COM port"
& $pio run -e $target -t upload --upload-port $port
```

After a successful upload, list the ports again. Change `$port` if the device re-enumerated. Use the configured monitor speed, initially 115200.

```powershell
& $pio device list
& $pio device monitor --port $port --baud 115200
```

Close the monitor with Ctrl+C. Check the reset reason, flash/PSRAM report, touch acknowledgement and display/input initialisation. Connected builds show the face and colour ring at startup. Keep `src/boot.png` at 240 × 240, opaque 8-bit RGB, non-interlaced. It is embedded separately from the website artwork and drawn before the backlight comes on. `offline` retains labelled RGB patches. Watch for `CW`, `CCW`, `Press`, `Swipe up`, `Swipe down`, `Swipe left` and `Swipe right` in the log. Free heap and PSRAM are reported once a minute for the [bench tests](TESTING.md).

## 6. Web settings and OTA

PlatformIO embeds `src/controllers.js` and `src/preset_import.js` in the application. `/device` reports `multiple: true` on the room build. `/controllers` reports cached status and names. The **Test** button posts an address to `/test` on the dial; the dial sends only GET requests to WLED.

The All Lights library lives separately in `/all-lights.json` on LittleFS in the existing `spiffs` data partition. The first import initialises a blank partition; an unrecognised nonblank filesystem is never formatted. A staged file is read back before atomic rename. Do not upload a filesystem image over this partition. `/library` reads the local library; its POST handler accepts revision-checked imports and confirmed edits or removals. The browser must be able to reach the saved WLED addresses directly over HTTP.

On `room`, look for **All Lights: N local presets loaded** on serial after startup or a library save. This is separate from each controller's **WLED: N presets received**. The HTTP task loads the library and publishes a menu for the dial. With at least one entry, swipe down from All Lights → Brightness for Presets. No browser is needed for recall. After a turn settles, the network workers read `/json` for current capabilities, segment IDs and undo state. They check the library revision before writing a translated `/json/state` patch. A controller still busy two seconds after the selection delay is skipped. A missed acknowledgement never triggers a preset retry.

During local recall each worker can retry the initial `/json` read once after 100 ms. If opening the state connection fails before the request body is sent, the worker releases the client, waits 100 ms and tries once with a fresh client. The Wi-Fi session and library revision must still match before sending.

Look for `Settings: server ready`. Hold the screen for 1.5 seconds for the dial-specific mDNS URL and numeric address. The page is compiled from `src/page.h`; no filesystem image is required. A separate HTTP server task handles requests. Settings are stored as one versioned NVS value and read on boot. By default recovery starts after 60 seconds without an initial address or immediately when the knob is held through startup. With multiple profiles the worker advances after 15 seconds offline. DHCP retries do not run on static profiles.

On first installation check `Settings: open hotspot ready` and `Settings: captive DNS ready`. Join the indicated `WLED-Dial-XXXXXX` AP. DNS listens on the AP address only. Phone connectivity checks over HTTP redirect to the setup form; the phone may instead show a sign-in notification or require opening `http://192.168.4.1/` manually.

For manual OTA select **Security & Updates**, download a backup, enter the maintenance code from the dial and choose `.pio\build\room\firmware.bin` for multiple controllers or `.pio\build\crowpanel\firmware.bin` for single-target operation. Use a trusted build for this board. Do not select a bootloader, combined flash dump, WLED controller firmware or offline image. Keep power connected. The server streams to the inactive 6.25 MiB slot, checks a project marker and uses ESP-IDF image validation before selecting that slot. This checks compatibility only. Verify the new version after restart. Use USB recovery if a valid image fails to boot.

[PlatformIO run options](https://docs.platformio.org/en/latest/core/userguide/cmd_run.html) · [Serial ports](https://docs.platformio.org/en/latest/core/userguide/device/cmd_list.html) · [Serial monitor](https://docs.platformio.org/en/latest/core/userguide/device/cmd_monitor.html)

## USB web installer

Open the [USB installer](https://jayajosh.github.io/WLED-Dial/install/) in desktop Chrome or Edge. See [installation and recovery](INSTALL.md#browser-installation) for the USB steps. The **Try the dial** simulator runs independently of USB.

For a local build use Node.js 22 or newer, npm, Git and the PlatformIO Python from step 1. The command below **refreshes `release/v…/` and `site/install/dist/`**. Save any older candidate with the same version elsewhere first. Both directories are ignored. The installer is built without connecting to a serial port.

```powershell
$python = Join-Path $env:USERPROFILE ".platformio\penv\Scripts\python.exe"
npm.cmd ci --ignore-scripts
& $python -X utf8 tools/build_installer.py
& $python -m http.server 8788 --bind 127.0.0.1 --directory site
```

After a successful build, open <http://127.0.0.1:8788/install/>. Serve only `site/`. Use HTTPS for remote hosting. Opening the HTML as a local file will not work. On Linux with PlatformIO Core 6.1.19 available to `python`, use `npm ci --ignore-scripts`, `npm run installer` and `npm run serve`.

The builder runs the isolated `room` package and audit, checks the partition layout, generates the versioned manifest and bundles Espressif's USB tools locally. `node tools/check_installer.mjs` rechecks the staged firmware, loader and simulated writes without hardware. Never copy a workspace `.pio` binary or private backup into the site.

**GitHub Pages:** the manual **Publish WLED Dial site** workflow runs on the default branch and uploads only `site/`. **Include the verified USB installer firmware** is checked by default. A demo-only run removes hosted firmware. The firmware and installer sources must be in the checkout. A local build alone does not publish anything. See the [deployment steps](../.github/PAGES.md).
