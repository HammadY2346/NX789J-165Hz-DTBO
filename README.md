# RedMagic 10 Pro / 10S Pro — True 165Hz / 185Hz / 200Hz On-Device DTBO Auto-Patcher (`NX789J`)

Universal **on-device DTBO auto-patching Magisk / KernelSU module** + display unlock for **RedMagic 10 Pro / 10S Pro (`NX789J` / `NX789S`, Raydium `RM692H5`)** on Android 15 & 16 (`RedMagicOS`).

> **True Hardware Overclock Achieved (`167.33 Hz` @ 165Hz, `~176.93 Hz` @ 185Hz):**  
> Unlike legacy cosmetic DTBOs (`v1.0`–`v1.3`) that only changed software FPS labels while physical TE stayed capped at `144.2 Hz`, **`v2.0.0` injects Raydium `RM692H5` `FE 40 / FE D4` DDIC timing-override registers + matched DSI PHY timings (`5454 µs` / `4865 µs` / `4500 µs`)** with hardware TE sync kept **ON** (`te-using-te-pin = true`), achieving **verified physical `167.33 Hz` scanout** (`0` DSI errors).

![device](https://img.shields.io/badge/device-NX789J%20%2F%20NX789S-red)
![panel](https://img.shields.io/badge/panel-RM692H5-blue)
![android](https://img.shields.io/badge/Android-15%20%2F%2016-green)
![release](https://img.shields.io/badge/release-v2.0.0-brightgreen)
![refresh](https://img.shields.io/badge/refresh-144Hz%20%E2%86%92%20True%20165Hz%2B-orange)

---

## Download Latest Release (`v2.0.0`)

- **Universal On-Device Auto-Patcher (`44,507` B):**  
  [nx789j_165hz_autopatcher_v2.0.0.zip](https://github.com/HammadY2346/NX789J-165Hz-185Hz-200Hz-DTBO-AutoPatcher/releases/download/v2.0.0/nx789j_165hz_autopatcher_v2.0.0.zip)
- **SHA-256:** `fe3ede1feaab28b8296d532fe9c1c0e4a75e056d96198b891d2349d8cfbf1537`

### Why v2.0.0 Ships Zero Prebuilt `dtbo.img` (OTA-Proof!)
Instead of shipping a hardcoded 25 MB `dtbo.img` from a single firmware version, `v2.0.0` bundles an open-source **17 KB native ARM64 ELF FDT/DTBO patcher** ([`tools/dtbo_patcher.c`](tools/dtbo_patcher.c)):
1. Reads your phone's **own live stock `dtbo_<slot>`** during installation.
2. Saves dual backups (`dtbo_stock_<slot>.img` + `.sha256` to `/data/adb/nx789j_165hz_backup/` and `/sdcard/`).
3. Patches all `33` `bf237_rm692h5` panel entries cleanly on-device, re-parses every FDT in RAM to validate it, flashes via `dd`, and verifies **full SHA-256 readback** (auto-restores stock on any mismatch).

---

## Stability Ratings & Installer Presets

During installation (`customize.sh`), **Volume Keys** let you choose the exact mode you want:

| Preset | Volume Key Combo | Stability Tag | Hardware DTBO | Measured Physical TE (`PresentFence`) | Best For |
| --- | --- | --- | --- | --- | --- |
| **165 Hz Only** | `Vol+` -> `Vol+` | **`[STABLE — RECOMMENDED]`** | Adds `timing@4` (`165 Hz`, `5454 µs`) | **`167.33 Hz`** (`5.976 ms`, `0` DSI errs) | Daily driver: true 165 Hz + clean panel headroom |
| **165 + 185 Hz** | `Vol+` -> `Vol-` -> `Vol+` | **`[STABLE (~177Hz REAL)]`** | Adds `timing@4` (`165`) + `timing@5` (`185`, `4865 µs`) | **`176.91–176.93 Hz`** (`5.652 ms`, `0` DSI errs) | Pushing max stable panel speed (~177 Hz cap) |
| **All-in-One (`165–200 Hz`)** | `Vol+` -> `Vol-` -> `Vol-` | **`[EXPERIMENTAL]`** | Adds `timing@4` (`165`) + `timing@5` (`185`) + `timing@6` (`200`, `4500 µs`) | Same `FE 40/FE D4` (`~177 Hz` cap; `200 Hz` untested) | Having every `60–200 Hz` toggle in Settings at once |
| **No-DTBO Software Mode** | `Vol-` | **`[STABLE]`** | Stock untouched (or restores stock backup) | **`~144.2 Hz`** | Zero `/vendor` overlays, 100% OTA-safe 3rd-party `144 Hz` |

*Non-interactive install override:* create `/data/local/tmp/nx789j_165hz.conf` before flashing:
```sh
DTBO_MODE=165          # 165 | 185 | 200 | all | none  (all == 200)
WATCHER_MODE=dynamic   # dynamic | stock
```

---

## Smart Dynamic Refresh Behavior (All Apps Unlocked!)

Even at `144 Hz`, RedMagicOS's `ScreenRefreshRateController.isNonStandardFpsMode()` hard-caps non-whitelisted 3rd-party apps & custom launchers at **`120 Hz`**. Selecting **Smart Dynamic (`Vol+` at step 3/3)** uses the ROM's native `Settings.System.lock_refresh_rate=1` path safely per selected Settings mode:

| Settings Selection | `mode` | `lock_refresh_rate` | Live Dynamic Range (All 3rd-Party Apps & Launchers) |
| --- | :---: | :---: | --- |
| **Auto** | `0` | `0` | **100% Stock `60–144 Hz`** (guarded against RedMagic's `120 Hz` lock trap) |
| **60 / 90 / 120 Hz** | `1 / 2 / 3` | `0` | Stock fixed manual rates |
| **144 Hz** | `4` | `1` | **Dynamic `60 -> 144 Hz`** across all apps *(Camera stays `60 Hz`)* |
| **165 Hz** | `5` | `1` | **Dynamic `60 -> 165 Hz`** across all apps *(Camera stays `60 Hz`)* |
| **185 Hz** | `6` | `1` | **Dynamic `60 -> 185 Hz`** across all apps *(Camera stays `60 Hz`)* |
| **200 Hz** | `7` | `1` | **Dynamic `60 -> 200 Hz` `[EXPERIMENTAL]`** *(Camera stays `60 Hz`)* |

---

## What Else Is Included

- **SurfaceFlinger Offsets (`/vendor/etc/display/advanced_sf_offsets.xml`):** Adds `fps="165"` (`SfDurationPercentage="171"`), `fps="185"` (`192%`), and `fps="200"` (`207%`) with `AppDuration="10333333"` (`~10.35–10.38 ms` SF budget matching stock `144 Hz`).
- **Thermal & Game Ceiling:** Raises `thermallevel_to_fps.xml` thermal levels `1–2` from `144` to `165` (keeping levels `3–10` stock) and sets `ro.surface_flinger.game_default_frame_rate_override=165`.
- **Clean Down-Switch Restore (`timing@0..3`):** `timing@0..3` inject Raydium restore writes (`FE D4 23=05 24=AF` + `FE 40 6F=61`) so switching back down to `60–144 Hz` resets DDIC registers cleanly.
- **Safety Stack:**
  - Dual stock DTBO backup before any write + automatic SHA-256 readback verify/restore.
  - Double-patch guard (`dtbo_patcher` refuses patching an already-modified DTBO without a SHA-verified stock backup).
  - Exact SELinux labeling (`u:object_r:vendor_configs_file:s0`).
  - **2-failed-boot anti-bootloop watchdog** (`post-fs-data.sh` auto-disables if `sys.boot_completed=1` fails twice).
  - **OTA-safe `uninstall.sh`**: restores stock `dtbo_<slot>` **only** if `dtbo_<slot>` still matches our patched SHA-256 (never overwrites a newer OTA DTBO).

---

## Live Measured Hardware Results (`NX789J`, TE Pin ON)

| Configuration | `TransferTime` | Physical `PresentFence` | `msm_drm` IRQ/s | Kernel DSI Errors |
| --- | :---: | :---: | :---: | :---: |
| Stock `144 Hz` (`mode=4`) | `6235 µs` | **`144.2 Hz`** (`6.935 ms`) | — | `0` |
| **True `165 Hz` (`FE 40/FE D4`, `mode=5`)** | `5454 µs` | **`167.33 Hz`** (`5.976 ms`, `n=188`) | `339.5/s` | **`0`** |
| **True `185 Hz` (`FE 40/FE D4`, `mode=6`)** | `4865 µs` | **`176.91–176.93 Hz`** (`5.652 ms`, `n=188`) | `339.5–359.2/s` | **`0`** |

*(Measured on `NX789J`, `RedMagicOS11.0.12MR`, `ro.boot.dtbo_idx=18` with `com.pmahz/.MainActivity` active scrolling.)*

---

## Installation & Warnings

> ⚠️ **DTBO Safety & Android 15 Caution:**  
> Modifying `dtbo` always carries risk (a corrupted flash can cause a black screen, recoverable via 9008 EDL or switching slot / restoring your `/sdcard/dtbo_stock_<slot>_*.img` backup). On **Android 15** (RedMagicOS 10), Settings caps the UI list at `144 Hz` and forcing `165 Hz` via third-party LSPosed modules caused flicker/reboots — **Android 16 (`RedMagicOS 11`) is strongly recommended**.

### Option A: Flash via KernelSU / SukiSU Ultra / Magisk / APatch Manager
1. Download [`nx789j_165hz_autopatcher_v2.0.0.zip`](https://github.com/HammadY2346/NX789J-165Hz-185Hz-200Hz-DTBO-AutoPatcher/releases/download/v2.0.0/nx789j_165hz_autopatcher_v2.0.0.zip).
2. Flash in your root Manager and press **`Vol+` / `Vol-`** to choose your preset.
3. **Reboot** once applied. *(If `meta-overlayfsx` says Pending changes, reboot first then install.)*

### Option B: Non-Interactive Install via ADB (`ksud`)
```sh
adb push nx789j_165hz_autopatcher_v2.0.0.zip /data/local/tmp/
adb shell su -c "printf 'DTBO_MODE=165\nWATCHER_MODE=dynamic\n' > /data/local/tmp/nx789j_165hz.conf && ksud module install /data/local/tmp/nx789j_165hz_autopatcher_v2.0.0.zip"
adb reboot
```

---

## Verification & Rollback

### Self-Test Suite (`tests/test_165hz.py`)
```sh
python tests/test_165hz.py --duration 6
python tests/test_165hz.py --compare --duration 6
```

### Clean Rollback
- **Uninstall via Root Manager & Reboot:** Automatically resets `peak/min/lock_refresh_rate`, reverts `mode 5/6/7 -> 4`, cleans `all_refresh_rate`, and OTA-safely restores your verified stock `dtbo_<slot>` backup.
- **Manual Emergency DTBO Restore:**
  ```sh
  dd if=/sdcard/dtbo_stock__b_<timestamp>.img of=/dev/block/by-name/dtbo_b bs=4096
  sync
  ```

See [docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md) for the full binary DTBO/FDT structure and Raydium DDIC register breakdown.
