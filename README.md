# RedMagic 10 Pro / 10S Pro — NX789J 165Hz DTBO & Display Fix (Android 16)

Adds a **`165 Hz` software display mode (`timing@4`)**, tuned SurfaceFlinger offsets, thermal ceiling lift, and a systemless bypass for RedMagicOS's `120 Hz` third-party app cap on the RedMagic 10 Pro / 10S Pro (`NX789J` / `NX789S`), which ship capped at 144 Hz. Made and tested on **Android 16** (`RedMagicOS11.0.9MR` & `RedMagicOS11.0.14MR`), where it works the same on China and global firmware.

![device](https://img.shields.io/badge/device-NX789J%20%2F%20NX789S-red)
![panel](https://img.shields.io/badge/panel-RM692H5-blue)
![android](https://img.shields.io/badge/Android-16-green)
![release](https://img.shields.io/badge/release-v1.4.0-brightgreen)
![android15](https://img.shields.io/badge/Android%2015-not%20recommended-yellow)
![refresh](https://img.shields.io/badge/refresh-144Hz%20%E2%86%92%20165Hz-orange)

> [!IMPORTANT]
> **`165 Hz` is Software / Cosmetic Only on `RM692H5` (Hardware Limit: `~144.2 Hz`):**
> Android `DisplayMode`, RedMagicOS (`resultFps=165`), `SurfaceFlinger` (`165.00 Hz`, `SF duration 10.36 ms`), Qualcomm HWC (`TransferTime: 5442 µs`), and `msm_drm` can all unlock and pace at `165 Hz` in software, **but true physical `165 Hz` cannot be achieved because of a hardware DDIC limitation** on the Raydium `RM692H5` panel (`te-using-te-pin = true`). Live `PresentFence` testing across `2f 00`, every unlisted `0x2f` slot (`01–04`, `11–13`), and RedMagic 12 Pro+ (`RM692M0`) firmware analysis confirmed that Raydium burns refresh profiles into factory DDIC MTP banks and `RM692H5`'s hardware ceiling is **`~144.2 Hz` (`144.12–144.28 Hz` measured)** — matching the same finding on RedMagic 11 Pro (`NX809J`).
>
> **What `v1.3.0-aio` / `v1.2.3-smart-auto` genuinely achieves (`120 Hz → ~144.2 Hz` in all apps):**
> 1. **Unlocks true `~144.2 Hz` across 3rd-party apps & custom launchers:** Even in stock `144 Hz` (`mode=4`), ZTE / RedMagicOS caps non-whitelisted apps at **`120 Hz`**. Our Smart Auto Watcher (`lock_refresh_rate=1` only when `mode=5` is active) lifts third-party apps from `120 Hz` up to the panel's true **`~144.2 Hz`** scanout while keeping **Auto** at stock `60–144 Hz` and **Camera** at `60 Hz`.
> 2. **Exposes a clean `165 Hz` software mode (`5442 µs` burst transfer time):** Apps querying `Display.getRefreshRate()` see `165 Hz`, paired with tuned `171%` SF offsets (`0.3/s` missed frames, `0` kernel DSI errors).

> ⚠️ **Read the warnings.** Modifying the device-tree overlay (`dtbo`) always carries risk:
> a bad flash gives a **black screen** (recoverable via EDL/slot restore), and running
> custom DTBOs is at your own risk. Always keep your stock `dtbo` backup.

> ⚠️ **Android 15: not recommended for now.** On Android 15 (RedMagic OS 10),
> **Settings → Display → Refresh rate does not show 165 Hz** even after flashing;
> its list stops at 144 Hz. That's why selecting 165 Hz there needs an LSPosed
> module. On Android 15 **global** firmware, switching to 165 Hz through such a
> module caused **screen flicker and reboots**. Android 15 seems stricter than
> Android 16 here, and it has not been re-tested yet. Until it is, use this mod
> on **Android 16** (China or global), where Settings lists 165 Hz by itself and
> no module is needed. If you still try the Android 15 file, keep your stock
> `dtbo` backup ready, and don't force 165 Hz through a module:
> [AutoHz Max](https://github.com/HammadY2346/RedMagic-AutoHz-Max) 1.3 and later
> no longer run on Android 15.

---

## What it does

The RM692H5 is a command-mode DSC panel with stock timings of 60 / 90 / 120 /
144 Hz, all transferred in 6235 µs. This mod injects a new **`timing@4` = 165 Hz**
(cloned from the stock 144 Hz timing, transfer-time scaled to 5442 µs) into the
panel node of the device's own `dtbo`, so Android gets a real selectable 165 Hz
mode. Nothing else in the dtbo is changed. See
[docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md).

## Requirements

- RedMagic 10 Pro / 10S Pro (`NX789J` or `NX789S`) on **Android 16** (Android 15: see the warning above).
- **Unlocked bootloader** with AVB verification disabled (if you're already
  rooted via a patched `init_boot`, this is done).
- Root (KernelSU / Magisk) for the installer zip, **or** EDL / fastboot for the raw image.

## What's New in v1.3.0 (Discoveries & Fixes)

Flashing the 165 Hz DTBO alone exposes `timing@4` (`165 Hz`), but live testing on Android 16 (`RedMagicOS11`) uncovered three system-side bottlenecks — all fixed in `v1.3.0` without touching `/system/framework/services.jar`:

1. **SurfaceFlinger 165 Hz Offsets (`/vendor/etc/display/advanced_sf_offsets.xml`):** Stock ROM omits `fps="165"` from Qualcomm's offset table read by `libcomposerextn.qti.so` (`vendor.display.target.version = 6`), causing unnecessary late frames. `v1.3.0` adds `fps="165" SfDurationPercentage="171"` (`~10.36 ms` SF budget, matching stock 144 Hz's `10.35 ms`) and `AppDuration="10333333"` across Devices 4–6 — dropping missed frames to `0.3/s` (matching stock `144 Hz`, `0` kernel DSI errors).
2. **Thermal & Game Ceilings:** Stock `/vendor/etc/display/thermallevel_to_fps.xml` caps thermal levels 1–2 at `144 Hz` and `ro.surface_flinger.game_default_frame_rate_override` stops at `144`. Both are raised cleanly to `165` (thermal throttling levels 3–10 stay stock).
3. **Native Bypass for RedMagicOS's `120 Hz` Third-Party App Cap:** Bytecode inspection of `/system/framework/services.jar` (`ScreenRefreshRateController`) showed `isNonStandardFpsMode()` flags `mode=4/5` and `getSettingsFpsByTopPackage()` hardcodes `120 Hz` for non-whitelisted apps & custom launchers. Meanwhile, `GlobalSettingFpsController$SettingsObserver` natively watches `Settings.System.lock_refresh_rate`, which routes through `processLockedState()` to bypass the `120 Hz` cap on every app (keeping Camera safely at `60 Hz`), lifting third-party apps from `120 Hz` up to the panel's real `~144.2 Hz` scanout. The `service.sh` **Smart Auto Watcher** sets `lock_refresh_rate=1` **only** when `165 Hz` (`mode=5`) is selected and clears it (`0`, `peak_refresh_rate=144.0`) in **Auto (`mode=0`)** so Auto stays on stock `60–144 Hz`.
4. **Bootloop-Safe & OTA-Safe Rollback:** Anti-overwrite stock DTBO backup (`/data/adb/nx789j_165hz_backup/` + `/sdcard/dtbo_stock_<slot>_*.img`), SHA-256 readback verification, exact `u:object_r:vendor_configs_file:s0` SELinux labels, 2-failed-boot auto-disable guard, and OTA-safe stock DTBO restore on uninstall.

## Which ZIP Should I Pick? (`v1.4.0` / `v1.3.0` / `v1.0`)

All display modules share `id=nx789j_165hz_display_fix`, so flashing one cleanly replaces any previous variant — **flash only ONE**.

### New Hardware-Honest `v1.4.0` Packages (Recommended)

| Package | Needs 165Hz DTBO? | Overlays `/vendor`? | Auto (`0`) | 144 Hz (`4`) | 165 Hz (`5`) | Best For | Download |
|---|---|---|---|---|---|---|---|
| **True `144 Hz` Unlock (`No-DTBO`) ⭐ Recommended** | **No** *(Stock DTBO)* | **None** *(0 conflicts, no overlayfs needed)* | Stock `60–144 Hz` | **Unlocks true `60–144.2 Hz` in ALL 3rd-party apps & launchers** (`Camera=60 Hz`) | Stock `144 Hz` *(if DTBO exists)* | **Most users:** highest real smoothness, 100% OTA-proof, zero DTBO risk | [`nx789j_true_144hz_unlock_no_dtbo_v1.4.0.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.4.0/nx789j_true_144hz_unlock_no_dtbo_v1.4.0.zip) |
| **`165 Hz` Toggle → True `60–144 Hz`** | **Yes** *(`v1.0` DTBO)* | `advanced_sf_offsets.xml` (`171%` safety net) | Stock `60–144 Hz` | **100% Stock ZTE** *(120 Hz app cap kept)* | **Unlocks true `60–144.2 Hz` in ALL apps** *(no cosmetic 165 Hz drift)* | Users with `165 Hz` DTBO who want Auto & 144 Hz stock and `165 Hz` as an all-apps `60–144 Hz` toggle | [`nx789j_165hz_toggle_true_144hz_v1.4.0.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.4.0/nx789j_165hz_toggle_true_144hz_v1.4.0.zip) |

### `165 Hz` Software-Paced Packages (`v1.3.0`, Android 16)

| Package | What's inside & how each mode behaves | Download |
|---|---|---|
| **All-in-One (`v1.3.0-aio`)** | Flashes `165 Hz` DTBO + `171%` SF Offsets + Thermal `165` + Smart Auto Watcher: **Auto** stays `60–144 Hz`; **`165 Hz`** exposes cosmetic `165 Hz` in software + unlocks `120 → ~144.2 Hz` physically across apps + OTA-safe rollback | [`nx789j_165hz_aio_v1.3.0.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_aio_v1.3.0.zip) |
| **Display Fix Only (`v1.2.3-smart-auto`)** | Same watcher, `171%` SF offsets, and thermal `165` as AIO (without DTBO flasher; use if `v1.0` `165 Hz` DTBO is already flashed) | [`nx789j_165hz_display_fix_v1.2.3_smart_auto.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_display_fix_v1.2.3_smart_auto.zip) |
| **Display Fix Only (`v1.2.1-stock-auto`)** | `171%` SF offsets + thermal `165` + game override `165` only (no watcher, leaves ZTE Auto & `120 Hz` app cap untouched) | [`nx789j_165hz_display_fix_v1.2.1_stock_auto.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_display_fix_v1.2.1_stock_auto.zip) |
| **Display Fix Only (`v1.2-full-165hz`)** | Aggressive preset forcing `zte_feature_lockrefreshrate_automode=165` and `peak_refresh_rate=165.0` | [`nx789j_165hz_display_fix_v1.2_full_165hz.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_display_fix_v1.2_full_165hz.zip) |

### DTBO-Only / Raw Images (`v1.0`)

| Firmware | Installer zip (Magisk/KSU) | Raw image (EDL / fastboot) |
|----------|----------------------------|----------------------|
| **Android 16 (DTBO only)** | [NX789J-165Hz-dtbo-A16-installer-v1.0.zip](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.0/NX789J-165Hz-dtbo-A16-installer-v1.0.zip) | [dtbo_165hz.A16.img](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.0/dtbo_165hz.A16.img) |
| **Android 15** ⚠️ not recommended, see the warning | [installer zip](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.0/NX789J-165Hz-dtbo-installer-A15-v1.0.zip) | [dtbo_165_a15.img](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.0/dtbo_165_a15.img) |

> All files live on the [**Releases**](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases) page — flash **only one** display-fix/AIO zip (they share module ID `nx789j_165hz_display_fix`).

> Build from **Device firmware's own dtbo** — do not cross-flash A16 on A15.
> The DEV0 panel block is identical across the two, but the DEV1 variant and the
> rest of the container differ.

## Install

### Option A1 — True `144 Hz` Unlock (`No-DTBO v1.4.0`, Recommended for Stock `dtbo`)
- **No DTBO flash, no `/vendor` overlays, no `meta-overlayfs` needed, zero Module Conflict Detector warnings, 100% OTA-proof.**
1. Download **`nx789j_true_144hz_unlock_no_dtbo_v1.4.0.zip`**.
2. SukiSU Ultra / KernelSU / Magisk → **Modules → Install from storage** → pick the zip → **Reboot**.
3. Set **Display → Refresh rate → 144 Hz** to unlock true **`60–144.2 Hz`** across all 3rd-party apps & launchers (Camera stays `60 Hz`), or **Auto** for stock `60–144 Hz`.

### Option A2 — All-in-One (`v1.3.0-aio`) or `165 Hz` Toggle (`v1.4.0`)
> **KernelSU / SukiSU Ultra Note:** Because `v1.4.0` (`165 Hz` Toggle), `v1.3.0-aio`, and `v1.2.x` Display Fix zips overlay `/vendor/etc/display/`, make sure `meta-overlayfs` / `meta-overlayfsx` is active. If SukiSU Ultra reports *"Pending changes — Reboot to apply changes first"*, reboot once first, then install.
>
> **Module Conflict Detector Note:** If you also use GPU driver modules (e.g. `adreno_gpu_driver`), Module Conflict Detector may report `[LOW][path_collision] /vendor (entry_types=symlink)`. That is a harmless false positive caused by KernelSU's shared `system/vendor -> ../vendor` directory symlink — our module only overlays XMLs in `/vendor/etc/display/`, so there are zero overlapping files and both modules work together cleanly (`No-DTBO v1.4.0` avoids `/vendor` altogether).

1. Download **`nx789j_165hz_aio_v1.3.0.zip`** (or flash **`NX789J-165Hz-dtbo-A16-installer-v1.0.zip`** + **`nx789j_165hz_toggle_true_144hz_v1.4.0.zip`** if you want `144 Hz` kept stock and **`165 Hz`** acting as an on-demand `60–144 Hz` all-apps toggle).
2. SukiSU Ultra / KernelSU / Magisk → **Modules → Install from storage** → pick the zip.
3. For `v1.3.0-aio` / `v1.0`, it verifies device & SDK, backs up stock `dtbo_<slot>` to `/data/adb/nx789j_165hz_backup/` **and** `/sdcard/dtbo_stock_<slot>_<date>.img`, and flashes/verifies `dtbo_165.img`.
4. Reboot.

Or via ADB (`ksud`):
```sh
adb shell su -c "ksud module install /sdcard/Download/nx789j_true_144hz_unlock_no_dtbo_v1.4.0.zip"
adb reboot
```

### Option B — Raw image via EDL (ZTE / nubia tool)
Recommended on RedMagic, where fastboot can be unreliable. Flash **only the `dtbo`
partition** — do not touch anything else.

1. Back up your current dtbo first (this is your restore image — pull it to your PC):
   ```sh
   adb shell su -c "dd if=/dev/block/by-name/dtbo$(getprop ro.boot.slot_suffix) of=/sdcard/dtbo.stock.img"
   ```
2. Boot the phone into **EDL / 9008** mode and open your **ZTE / nubia EDL tool box**
   (QFIL or `edl` work too, with the SM8750 firehose).
3. Write **only** the `dtbo` partition with `NX789J-dtbo-165-A16.img` (or `-A15` for
   Android 15):
   ```sh
   # e.g. with bkerler's edl:
   edl w dtbo NX789J-dtbo-165-A16.img
   ```
4. Reboot.

> `fastboot flash dtbo <img>` also works if your fastboot is set up, but EDL is the
> reliable, always-recoverable route on RedMagic. Do **not** use `fastboot boot`.

## Enable 165 Hz

The mode exists after flashing; tell Android to use it:
```sh
adb shell settings put system peak_refresh_rate 165
adb shell settings put system min_refresh_rate 60    # 60 lets it idle down; set 165 to force constant
```
Also set the highest option in **RedMagic Settings → Display → Refresh rate**, and
make sure no battery saver / 60 Hz lock is active. On Android 16 that page lists
**165 Hz** by itself. On Android 15 it stops at 144 Hz and only an LSPosed module
can add 165 Hz there, which is not recommended right now (see the Android 15
warning at the top).

Verify via ADB or run the included automated diagnostic suite ([tests/test_165hz.py](tests/test_165hz.py)) while actively scrolling on the device:
```sh
adb shell "dumpsys SurfaceFlinger | grep -iE 'app duration|sf duration|refresh-rate|165\.00'"
adb shell settings get system lock_refresh_rate
adb shell settings get global ScreenRefreshRateController_resultFps

# Automated diagnostic + 144 Hz vs 165 Hz comparison suite
python tests/test_165hz.py --duration 6
python tests/test_165hz.py --compare --duration 6
python tests/test_165hz.py --duration 10 --save
```

## Restore stock

- **If using `nx789j_165hz_aio_v1.3.0.zip`:** Simply disable/uninstall the module in SukiSU Ultra / KernelSU / Magisk and reboot. Its `uninstall.sh` resets all refresh-rate settings (`peak_refresh_rate`, `min_refresh_rate`, `lock_refresh_rate`, `mode 5 → 4`, `all_refresh_rate`) and automatically restores your stock `dtbo` **if** an OTA hasn't already overwritten it.
- **Manual / EDL restore:** Flash your stock dtbo back via **EDL**, writing **only** the `dtbo`
  partition with the backup from `/sdcard/dtbo_stock_<slot>_<date>.img`:
```sh
# with bkerler's edl (or use your ZTE/nubia tool box / QFIL):
edl w dtbo dtbo.stock.img
```
Because EDL can rewrite any partition, a bad dtbo flash is always recoverable.

## After a firmware update

An OTA resets `dtbo` to stock. Just flash `nx789j_165hz_aio_v1.3.0.zip` (or the DTBO installer) again — it re-backs-up the new OTA's stock `dtbo` and re-applies `165 Hz`.

## Why SurfaceFlinger reports 165 Hz while TE stays ~144.2 Hz

This mod defines a **discrete `165 Hz` software DTBO mode** (`framerate = 165`, `mdp-transfer-time-us = 5442`, `DynFPS:false`, policy `[165,165]`) so the SoC display pipeline (`SurfaceFlinger` and `msm_drm`) does not hunt or fail mode-matching, and `advanced_sf_offsets.xml` (`171%`) keeps missed frames at `0.3/s` with `0` DSI errors.

However, physical output remains capped at **`~144.2 Hz`** because of a hardware DDIC limitation on Raydium `RM692H5` (`te-using-te-pin = true`). Live `0x2f` bank probing across every unlisted code and direct inspection of RedMagic 12 Pro+ (`RedMagicOS 12.0.21`) firmware proved why:

| Probe / Firmware | Panel / DDIC | `2f` Bank Code | Software Mode | Physical `PresentFence` Output | Kernel DSI Errors |
|---|---|---|---:|---:|---:|
| `NX789J` (`timing@4` baseline) | BOE `BF237` / `RM692H5` | `2f 00` | `165.00 Hz` (`5442 µs`) | `~144.2 Hz` (`6.938 ms`) | `0` |
| `NX789J` (`0x2f` slot probes `01–04`) | BOE `BF237` / `RM692H5` | `2f 01 / 02 / 03 / 04` | `165.00 Hz` (`5442 µs`) | `144.16–144.28 Hz` (`6.931–6.937 ms`) | `0` |
| `NX789J` (`0x2f` slot probes `11–13`) | BOE `BF237` / `RM692H5` | `2f 11 / 12 / 13` | `165.00 Hz` (`5442 µs`) | `144.12–144.17 Hz` (`6.936–6.938 ms`) | `0` |
| RedMagic 12 Pro+ (`dtbo.img`) | BOE `BF491` / **`RM692M0`** | `2f 12` (`165`) / `2f 13` (`185`) | Native `165 / 185 Hz` | Native DDIC MTP banks | — |

On `RM692M0` (RedMagic 12 Pro+), `165 Hz` (`2f 12`) and `185 Hz` (`2f 13`) differ by only that single `2f` bank-selector byte out of `163` init commands (using incompatible private vendor `fe` pages) — proving Raydium burns refresh-rate tables into factory DDIC MTP memory rather than computing them in DTBO commands. Without a factory `>144 Hz` `RM692H5` MTP bank, `165 Hz` remains **cosmetic/software-side only**, while `lock_refresh_rate=1` still delivers a real upgrade by lifting ZTE's **`120 Hz` third-party app cap** to the panel's true **`~144.2 Hz`** hardware limit.

## Credits

- **Inspiration — [KahramanEdit](https://github.com/KahramanEdit/NX809J-165Hz-DTBO)**:
  their NX809J (RedMagic 11 Pro) project explored exposing a `timing@4` `165 Hz` mode on `RM692H5` via DTBO. Thanks for the spark.
- **Built by Hammad Yasin** ([@HammadY2346](https://github.com/HammadY2346)):
  this is an **independent, from-scratch** mod for the NX789J, **not a port**. No
  NX809J files are used — the two phones have different SoCs (SM8750 vs SM8850) and
  firmware. The RedMagic 10/10S Pro's own `dtbo` was analyzed directly, the RM692H5
  panel's stock timings were read off the device, and a 165 Hz mode was synthesized
  from the phone's own 144 Hz timing, built separately for Android 15 and 16.

## License

[MIT](LICENSE).

## Disclaimer

Provided as-is, with no warranty. Modifying device partitions voids your warranty
and can brick your device. You are solely responsible for anything that happens to
your phone. Always keep your stock `dtbo` backup.
