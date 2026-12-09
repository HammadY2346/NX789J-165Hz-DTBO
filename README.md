# RedMagic 10 Pro / 10S Pro — NX789J 165Hz DTBO & Display Fix (Android 16)

Adds a **`165 Hz` software display mode (`timing@4`)**, tuned SurfaceFlinger offsets, thermal ceiling lift, and a systemless bypass for RedMagicOS's `120 Hz` third-party app cap on the RedMagic 10 Pro / 10S Pro (`NX789J` / `NX789S`), which ship capped at 144 Hz. Made and tested on **Android 16** (`RedMagicOS11.0.9MR` & `RedMagicOS11.0.14MR`), where it works the same on China and global firmware.

![device](https://img.shields.io/badge/device-NX789J%20%2F%20NX789S-red)
![panel](https://img.shields.io/badge/panel-RM692H5-blue)
![android](https://img.shields.io/badge/Android-16-green)
![release](https://img.shields.io/badge/release-v1.3.0--aio-brightgreen)
![android15](https://img.shields.io/badge/Android%2015-not%20recommended-yellow)
![refresh](https://img.shields.io/badge/refresh-144Hz%20%E2%86%92%20165Hz-orange)

> [!IMPORTANT]
> **Measured Hardware Output (`~144.2 Hz` physical TE cap):** Live Choreographer/frame-rate measurement on `NX789J` (matching the same finding on RedMagic 11 Pro `NX809J`) confirms that while Android `DisplayMode`, `SurfaceFlinger` (`165.00 Hz`, `SF duration 10.36 ms`), and `msm_drm` (`mdp_transfer_time = 5442 µs`) all switch to `165 Hz` mode, `timing@4` reuses `timing@3` (`144 Hz`)'s 522-byte Raydium `RM692H5` `2f 00` DCS command with `qcom,mdss-dsi-te-using-te-pin = true`. Because the DDIC's hardware TE pin still pulses at **`~144.2 Hz` (`143.8–144.9 Hz` measured)**, actual physical panel output remains capped around `~144.2 Hz` until a real `>144 Hz` `RM692H5` DCS command is discovered.
>
> **What `v1.3.0-aio` / `v1.2.3-smart-auto` genuinely delivers right now:**
> 1. **Unlocks true `~144.2 Hz` in 3rd-party apps & custom launchers** by bypassing RedMagicOS's `120 Hz` per-app cap (`lock_refresh_rate=1` only when `mode=5` is active; **Auto** stays stock `60–144 Hz` and **Camera** stays `60 Hz`).
> 2. **Exposes `165 Hz` to apps/games** querying `Display.getRefreshRate()` and shortens MIPI DSI burst transfer time (`6235 µs → 5442 µs`) with tuned `171%` SF offsets (`0.3/s` missed frames, `0` kernel DSI errors).

> ⚠️ **Read the warnings.** This drives the panel above its rated 144 Hz by
> modifying the device-tree overlay. A bad flash gives a **black screen**
> (recoverable) and, in rare cases, could stress the panel. Flashing is at your
> own risk. Keep your stock `dtbo` backup.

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

## Pick the right file for your firmware

### Android 16 — All-in-One & Display Fix (`v1.3.0`, Recommended)

| Package | What's inside | Download |
|---------|---------------|----------|
| **All-in-One (`v1.3.0-aio`) ⭐ Recommended** | 165 Hz DTBO flasher + SF Offsets (`171%`) + Thermal `165` + Smart Auto Watcher (`Auto=60–144 Hz`, `mode 5` unlocks `120 → ~144.2 Hz` across apps) + OTA-safe rollback | [nx789j_165hz_aio_v1.3.0.zip](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_aio_v1.3.0.zip) |
| **Display Fix Only (`v1.2.3-smart-auto`)** | Systemless Display Fix only (if 165 Hz DTBO is already flashed): Smart Auto Watcher (`lock_refresh_rate=1` only in `mode=5`), `171%` SF offsets, thermal `165` | [nx789j_165hz_display_fix_v1.2.3_smart_auto.zip](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_display_fix_v1.2.3_smart_auto.zip) |
| **Display Fix Only (`v1.2.1-stock-auto`)** | Systemless SF offsets + thermal `165` + game prop `165` only (no watcher, leaves stock Auto props untouched) | [nx789j_165hz_display_fix_v1.2.1_stock_auto.zip](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_display_fix_v1.2.1_stock_auto.zip) |
| **Display Fix Only (`v1.2-full-165hz`)** | Systemless SF offsets + thermal `165` + sets `zte_feature_lockrefreshrate_automode=165` & `peak_refresh_rate=165.0` | [nx789j_165hz_display_fix_v1.2_full_165hz.zip](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_display_fix_v1.2_full_165hz.zip) |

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

### Option A — All-in-One Installer zip (recommended)
> **KernelSU / SukiSU Ultra Note:** Because `v1.3.0-aio` and the standalone Display Fix zips overlay files under `/vendor/etc/display/`, make sure `meta-overlayfs` / `meta-overlayfsx` is active. If SukiSU Ultra reports *"Pending changes — Reboot to apply changes first"*, reboot once first, then install.
>
> **Module Conflict Detector Note:** If you also use GPU driver modules (e.g. `adreno_gpu_driver`), Module Conflict Detector may report `[LOW][path_collision] /vendor (entry_types=symlink)`. That is a harmless false positive caused by KernelSU's shared `system/vendor -> ../vendor` directory symlink — our module only overlays two XMLs in `/vendor/etc/display/`, so there are zero overlapping files and both modules work together cleanly.

1. Download **`nx789j_165hz_aio_v1.3.0.zip`** (or flash the `v1.0` DTBO zip + one standalone Display Fix zip).
2. SukiSU Ultra / KernelSU / Magisk → **Modules → Install from storage** → pick the zip.
3. It checks your device & SDK (`35`/`36`), backs up your current `dtbo_<slot>` to `/data/adb/nx789j_165hz_backup/` **and** `/sdcard/dtbo_stock_<slot>_<date>.img`, flashes & SHA-256 verifies the 165 Hz `dtbo`, and stages the systemless Display Fix overlays.
4. Reboot.

Or via ADB (`ksud`):
```sh
adb shell su -c "ksud module install /sdcard/Download/nx789j_165hz_aio_v1.3.0.zip"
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

This mod defines a **discrete `165 Hz` DTBO mode** (`framerate = 165`, `mdp-transfer-time-us = 5442`, `DynFPS:false`, policy `[165,165]`) so the SoC display pipeline (`SurfaceFlinger` and `msm_drm`) does not hunt or fail mode-matching, and `advanced_sf_offsets.xml` (`171%`) keeps missed frames at `0.3/s` with `0` DSI errors. However, because the Raydium `RM692H5` DDIC (`te-using-te-pin = true`) receives the same `0x2f 0x00` command as stock `144 Hz`, physical TE-gated frame output stays at **`~144.2 Hz`**. True `>144 Hz` physical refresh on `NX789J` (and `NX809J`) requires discovering a higher-rate factory DCS sequence for `RM692H5` without risking undocumented DDIC register writes.

## Credits

- **Inspiration — [KahramanEdit](https://github.com/KahramanEdit/NX809J-165Hz-DTBO)**:
  their NX809J (RedMagic 11 Pro) project showed that an RM692H5 panel can be driven
  past its stock cap with a device-tree change. That proved the idea was possible —
  thanks for the spark.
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
