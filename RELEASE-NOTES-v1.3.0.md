# v1.3.0 — NX789J 165 Hz All-in-One (DTBO + SF Offsets + 120 Hz App Cap Fix)

Combines the **165 Hz RM692H5 DTBO** installer (`v1.0`, Android 16) with the new systemless **SurfaceFlinger Offsets**, **Thermal `165 Hz` Lift**, **Smart Auto Watcher**, and **native `120 Hz` third-party app cap fix** discovered in RedMagicOS (`services.jar` / `libcomposerextn.qti.so`).

Tested on **RedMagic 10 / 10S Pro (`NX789J`)** running Android 16 (`RedMagicOS11.0.9MR`) and verified compatible with `RedMagicOS11.0.14MR` + SukiSU Ultra (`meta-overlayfsx`).

> [!IMPORTANT]
> **`165 Hz` is Software / Cosmetic Only on `RM692H5` (Hardware Limit: `~144.2 Hz`):** While Android `DisplayMode`, `SurfaceFlinger` (`165.00 Hz`), Qualcomm HWC (`5442 µs`), and `msm_drm` unlock and pace at `165 Hz` in software, exhaustive live `0x2f` slot probes (`01–04`, `11–13` → `144.12–144.28 Hz`, `0` DSI errors) and RedMagic 12 Pro+ (`RM692M0`) firmware inspection confirmed that Raydium `RM692H5` (`te-using-te-pin = true`) has a hardware DDIC MTP ceiling at **`~144.2 Hz`** (matching RedMagic 11 Pro `NX809J`).
>
> **What this release genuinely achieves right now:** ZTE / RedMagicOS caps non-whitelisted 3rd-party apps & launchers at **`120 Hz`** even in `144 Hz` mode. This module bypasses that `120 Hz` cap (`lock_refresh_rate=1` only in `mode=5`), **unlocking true `~144.2 Hz` across apps & custom launchers** while keeping **Auto** at `60–144 Hz` and **Camera** at `60 Hz`, paired with `171%` SF offsets (`0.3/s` missed frames, `0` DSI errors).

> ⚠️ **KernelSU / SukiSU Ultra Note:** Keep `meta-overlayfs` / `meta-overlayfsx` enabled so `/vendor/etc/display/` overlays mount at boot. If SukiSU Ultra says *"Pending changes — Reboot to apply changes first"*, reboot once before flashing. If Module Conflict Detector reports `[LOW][path_collision] /vendor (entry_types=symlink)` alongside GPU drivers, it is a harmless KernelSU `/vendor` directory-symlink false positive (zero overlapping files).

---

## What's New

- **All-in-One Flashable ZIP (`nx789j_165hz_aio_v1.3.0.zip` — Recommended):**
  - Backs up your stock active `dtbo_<slot>` to **both** `/data/adb/nx789j_165hz_backup/` (+ `.sha256`) and `/sdcard/dtbo_stock_<slot>_<timestamp>.img` before flashing (skips overwriting backups if `165 Hz` DTBO is already active), and verifies the write via SHA-256 readback.
  - Installs the complete systemless Display Fix in the same zip (no need to flash two packages).
  - **OTA-safe uninstall:** Uninstalling resets settings and restores stock `dtbo` **only** if an OTA hasn't overwritten the partition.
- **Fixes the RedMagicOS `120 Hz` Third-Party App & Launcher Cap (`v1.2.3+`):**
  - Uses RedMagicOS's native `Settings.System.lock_refresh_rate=1` only while `165 Hz` (`mode=5`) is active, bypassing `ScreenRefreshRateController.getSettingsFpsByTopPackage()`'s hardcoded `120 Hz` cap in non-whitelisted apps & custom launchers (`OneUIHome`, `Refresh Rate Checker`, etc.) while keeping Camera safely at `60 Hz`.
  - When **Auto (`mode=0`)** is selected, clears `lock_refresh_rate=0` and caps `peak_refresh_rate=144.0` so Auto remains stock `60–144 Hz`.
- **Tuned SurfaceFlinger Offsets (`advanced_sf_offsets.xml`):**
  - `SfDurationPercentage="171"` (`~10.36 ms` SF budget matching stock `144 Hz`) + `AppDuration="10333333"` on Devices 4–6 (`vendor.display.target.version = 6`), holding missed frames at `0.3/s` with `0` kernel DSI errors.
- **Thermal & Game Ceilings + Bootloop Guard:**
  - Raises `thermallevel_to_fps.xml` levels 1–2 to `165` (levels 3–10 unchanged), sets `ro.surface_flinger.game_default_frame_rate_override=165`, restores `u:object_r:vendor_configs_file:s0` SELinux labels, and auto-disables after 2 failed boots.
- **Included Test Suite (`tests/test_165hz.py`):** Read-only ADB diagnostic & `144 Hz` vs `165 Hz` comparison script.

---

## Assets

- **`nx789j_165hz_aio_v1.3.0.zip`** *(Recommended)* — All-in-One: 165 Hz DTBO (Android 16) + Display Fix `v1.2.3` (`14,398,340` bytes)
- **`nx789j_165hz_display_fix_v1.2.3_smart_auto.zip`** — Standalone Display Fix (Smart Auto Watcher + `lock_refresh_rate` 120 Hz cap fix; use if 165 Hz DTBO is already flashed) (`12,898` bytes)
- **`nx789j_165hz_display_fix_v1.2.1_stock_auto.zip`** — Standalone Display Fix without Smart Auto Watcher (`10,643` bytes)
- **`nx789j_165hz_display_fix_v1.2_full_165hz.zip`** — Standalone Display Fix setting `zte_feature_lockrefreshrate_automode=165` & `peak_refresh_rate=165.0` (`10,779` bytes)

> Looking for DTBO-only or raw `.img` files (or Android 15)? They remain available on [**v1.0**](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/tag/v1.0).

## Checksums (SHA-256)

```text
4abc499cb1b7ed25a8f38e792daa5d286f8ce81bc9dfe24683ce0c3edbcefed8  nx789j_165hz_aio_v1.3.0.zip
53edb09e1bc053c90ac34b1bda65ac058abe4594d08d41ec609d541984e1bb8c  nx789j_165hz_display_fix_v1.2.3_smart_auto.zip
f54d6c957e0232ec1accad3f828ecf76a33748c2df5cf05f2103f893adb2de6e  nx789j_165hz_display_fix_v1.2.1_stock_auto.zip
14f7f7eb344270f7522915081c9e7128aad1e045bbe40bbdd9e4891e1e23b7dd  nx789j_165hz_display_fix_v1.2_full_165hz.zip
```
