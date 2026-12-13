# v1.4.0 — True 144 Hz All-Apps Unlock (No-DTBO) & 165 Hz Toggle

Two clean, purpose-built systemless modules designed around what testing proved on the **`RM692H5`** display: since **true physical `165 Hz` is hardware-capped at `~144.2 Hz` by the DDIC**, the real upgrade is **bypassing ZTE / RedMagicOS's `120 Hz` third-party app cap** without sacrificing Auto mode or Camera.

Tested on **RedMagic 10 / 10S Pro (`NX789J`)** running Android 16 (`RedMagicOS11.0.14MR`), verified via live `SurfaceFlinger` & `sh -n` checks on stock `dtbo`.

---

## Which ZIP Should I Pick? (Complete Package Guide)

> **Rule:** Flash **only ONE** module/display-fix ZIP (all `v1.4.0` / `v1.3.0` / `v1.2.x` ZIPs share `id=nx789j_165hz_display_fix` and cleanly replace one another).

### Daily-Driver & Toggle Packages (`v1.4.0` — Hardware-Honest `60–144 Hz`)

| Package | DTBO Required? | `/vendor` Overlay? | Auto (`0`) | 144 Hz (`4`) | 165 Hz (`5`) | Best For |
|---|---|---|---|---|---|---|
| **[`nx789j_true_144hz_unlock_no_dtbo_v1.4.0.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.4.0/nx789j_true_144hz_unlock_no_dtbo_v1.4.0.zip)** ⭐ **Recommended** | **No** *(Stock DTBO)* | **None** *(0 conflicts, no overlayfs needed)* | Stock `60–144 Hz` | **Unlocks true `60–144.2 Hz` in ALL apps & launchers** (`Camera=60 Hz`) | Stock `144 Hz` (`lock=0`) if DTBO exists | **Almost everyone:** highest real physical smoothness, 100% OTA-proof |
| **[`nx789j_165hz_toggle_true_144hz_v1.4.0.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.4.0/nx789j_165hz_toggle_true_144hz_v1.4.0.zip)** | **Yes** *(`v1.0` DTBO)* | `advanced_sf_offsets.xml` (`171%` safety net) | Stock `60–144 Hz` | **100% Stock ZTE** *(120 Hz app cap kept)* | **Unlocks true `60–144.2 Hz` in ALL apps & launchers** (no cosmetic 165 Hz drift) | Users with `165 Hz` DTBO who want Auto & 144 Hz untouched and `165 Hz` as an all-apps `60–144 Hz` toggle |

### Previous `165 Hz` Software-Paced Packages (`v1.3.0` & `v1.0`)

| Package | DTBO Included? | What it does |
|---|---|---|
| [`nx789j_165hz_aio_v1.3.0.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_aio_v1.3.0.zip) | **Yes** | Flashes `165 Hz` DTBO + `171%` SF offsets + thermal `165`; Auto stays `60–144 Hz`, selecting **`165 Hz`** exposes cosmetic `165 Hz` in software while `lock_refresh_rate=1` unlocks `120 → ~144.2 Hz` physically |
| [`nx789j_165hz_display_fix_v1.2.3_smart_auto.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_display_fix_v1.2.3_smart_auto.zip) | No | Same Smart Auto Watcher + `171%` SF offsets + thermal `165` as AIO (without the DTBO flasher) |
| [`nx789j_165hz_display_fix_v1.2.1_stock_auto.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_display_fix_v1.2.1_stock_auto.zip) | No | `171%` SF offsets + thermal `165` + game override `165` only (no watcher, stock `120 Hz` app cap remains) |
| [`nx789j_165hz_display_fix_v1.2_full_165hz.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.3.0/nx789j_165hz_display_fix_v1.2_full_165hz.zip) | No | Aggressive preset forcing `zte_feature_lockrefreshrate_automode=165` and `peak_refresh_rate=165.0` |
| [`NX789J-165Hz-dtbo-A16-installer-v1.0.zip`](https://github.com/HammadY2346/NX789J-165Hz-DTBO/releases/download/v1.0/NX789J-165Hz-dtbo-A16-installer-v1.0.zip) | **Yes** | Standalone Android 16 `165 Hz` DTBO installer only (`timing@4`) |

---

## What's Included in `v1.4.0`

1. **`nx789j_true_144hz_unlock_no_dtbo_v1.4.0.zip` (`6,167` bytes)**
   - **Zero DTBO modification, zero `/vendor` file overlays:** No `meta-overlayfs` needed and zero Module Conflict Detector `/vendor` symlink warnings.
   - **Smart Mode Watcher (`service.sh`):** Sleeps `10s` when the screen backlight is off; sets `lock_refresh_rate=1`, `peak_refresh_rate=144.0`, `min_refresh_rate=60.0` **only when `144 Hz` (`mode=4`) is selected**, lifting third-party apps & launchers (`120 Hz → 144.2 Hz`) while Camera stays `60 Hz` and **Auto (`mode=0`)** remains stock `60–144 Hz`.
   - Includes 2-failed-boot anti-bootloop watchdog (`post-fs-data.sh`) & clean uninstall (`uninstall.sh`).

2. **`nx789j_165hz_toggle_true_144hz_v1.4.0.zip` (`10,274` bytes)**
   - **Built for users who already flashed the `165 Hz` DTBO (`v1.0`):** Keeps **Auto (`mode=0`)** and **144 Hz (`mode=4`)** 100% stock ZTE behavior.
   - **On-Demand All-Apps Toggle:** Selecting **165 Hz (`mode=5`)** activates `peak_refresh_rate=144.0`, `min_refresh_rate=60.0`, and `lock_refresh_rate=1`, running true **`60–144.2 Hz`** across all 3rd-party apps without cosmetic `165 Hz` TE drift (`Camera=60 Hz`).
   - Preserves stock thermal `144` limits, includes `advanced_sf_offsets.xml` (`171%`, `u:object_r:vendor_configs_file:s0`) as a `timing@4` safety net, 2-failed-boot watchdog, and clean `144 Hz` uninstall rollback.

---

## Checksums (SHA-256)

```text
064207cc64d283926142b65296b770015e296071035191734c327ef3aa339762  nx789j_true_144hz_unlock_no_dtbo_v1.4.0.zip
4db502f0d06f7a124c3bace413a3be2c97f338b456636883d7765edb0430ab19  nx789j_165hz_toggle_true_144hz_v1.4.0.zip
```
