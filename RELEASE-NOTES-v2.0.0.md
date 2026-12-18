# v2.0.0 — True 165Hz / 185Hz / 200Hz On-Device DTBO Auto-Patcher

**Download:** [`nx789j_165hz_autopatcher_v2.0.0.zip`](https://github.com/HammadY2346/NX789J-165Hz-185Hz-200Hz-DTBO-AutoPatcher/releases/download/v2.0.0/nx789j_165hz_autopatcher_v2.0.0.zip)  
**Size:** `44,507` bytes (~43 KB)  
**SHA-256:** `fe3ede1feaab28b8296d532fe9c1c0e4a75e056d96198b891d2349d8cfbf1537`

> Supersedes all `v1.0` / `v1.3.0` / `v1.4.0` releases (`id=nx789j_165hz_display_fix`, `versionCode=10`).

---

## Highlights & Major Upgrade Over `v1.x`

1. **True Hardware Overclock (Not Cosmetic!):**
   - Previous `v1.0`–`v1.3` builds kept `FE 40 / FE D4` stock, capping physical `PresentFence` at `144.2 Hz`.
   - `v2.0.0` injects Raydium `RM692H5` `FE 40` (`6F=48`) + `FE D4` (`14=00 1C=00 21=03 22=E0 23=03 24=E2 14=83`) register overrides with matched DSI PHY timings and hardware TE sync kept **ON** (`te-using-te-pin`), plus clean restore registers (`FE D4 23=05 24=AF` + `FE 40 6F=61`) on `timing@0..3`.
   - **Verified Live `PresentFence` Results (`NX789J`, `0` DSI errors):**
     - **`165 Hz [STABLE]`:** **`167.33 Hz`** real physical scanout (`5.976 ms`, `5454 µs` xfer, `339.5` IRQ/s)
     - **`185 Hz [STABLE (~177Hz REAL)]`:** **`176.91–176.93 Hz`** real physical scanout (`5.652 ms`, `4865 µs` xfer, `0` DSI errors)
2. **OTA-Proof On-Device ARM64 Patcher (`tools/dtbo_patcher.c`):**
   - Ships a 17 KB open-source AArch64 PIE ELF (`bin/dtbo_patcher`) instead of a hardcoded 25 MB `dtbo.img`.
   - Pulls your phone's **live stock `dtbo_<slot>`**, backs it up to both `/data/adb/nx789j_165hz_backup/` and `/sdcard/`, patches all `33` `bf237_rm692h5` entries on-device, validates in RAM, and verifies full **SHA-256 readback** after flashing.
3. **Interactive Volume-Key Installer (or `/data/local/tmp/nx789j_165hz.conf`):**
   - **`165 Hz Only [STABLE — RECOMMENDED]`** (`Vol+` -> `Vol+`)
   - **`165 + 185 Hz [STABLE (~177Hz REAL)]`** (`Vol+` -> `Vol-` -> `Vol+`)
   - **`All-in-One 165 + 185 + 200 Hz [EXPERIMENTAL]`** (`Vol+` -> `Vol-` -> `Vol-`, or `DTBO_MODE=all`)
   - **`No-DTBO [STABLE]`** (`Vol-` — dynamic `60–144 Hz` across all apps, zero `/vendor` overlays, auto-restores stock DTBO if previously flashed)
4. **Smart Dynamic Watcher (`60 -> 144 / 165 / 185 / 200 Hz`):**
   - `Auto (0)` stays **100% stock `60–144 Hz`** (`lock_refresh_rate=0`).
   - Selecting `144` / `165` / `185` / `200 Hz` unlocks **dynamic `60 -> target Hz`** across all 3rd-party apps & launchers via `lock_refresh_rate=1` (Camera remains `60 Hz`).
5. **Full SurfaceFlinger, Thermal & Bootloop Safety:**
   - `advanced_sf_offsets.xml` updated for `165` (`171%`), `185` (`192%`), and `200` (`207%`) + `AppDuration="10333333"`.
   - Thermal levels `1–2` raised to `165` (levels `3–10` stock).
   - 2-failed-boot anti-bootloop watchdog (`post-fs-data.sh`), double-patch refusal without verified stock backup, and OTA-safe `uninstall.sh`.
