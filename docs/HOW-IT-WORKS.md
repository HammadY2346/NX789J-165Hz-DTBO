# How It Works (`v2.0.0` Technical Reference)

## 1. Panel & DTBO Container Layout (`NX789J`)

- **Panel Hardware:** Raydium `RM692H5` (`qcom,mdss_dsi_bf237_rm692h5_6p8_dev0_dsc_cmd` & `dev1_dsc_cmd`), `1216×2688`, DSC 10bpc/8bpp (`2` slices `608×16`, topology `<2 2 1>`), driven in command mode with hardware TE pin enabled (`qcom,mdss-dsi-te-using-te-pin`, `qcom,mdss-dsi-te-check-enable`).
- **DTBO Table (`0xD7B7AB1E`):** `37` entries (`header_size=32`, `entry_size=32`, `page_size=4096`), total partition size `25,165,824` B (`24 MiB`).
- **Target Entries:** `33` of `37` entries carry `bf237_rm692h5_6p8_dev0/dev1_dsc_cmd` (`[1..9, 11..32, 34, 35]`). Live active board entry on tested `NX789J` is `ro.boot.dtbo_idx=18` (`e18`).
- **Duplicate Node Guard:** Each `bf237` overlay has two nodes matching the panel name (one reference stub without timings, one active node with child `qcom,mdss-dsi-display-timings`). `tools/dtbo_patcher.c` strictly targets only nodes with `qcom,mdss-dsi-display-timings`.

---

## 2. True Raydium `RM692H5` Hardware Overclock (`FE 40` + `FE D4`)

### Why `0x2f` Alone Stops at `144.2 Hz`
Stock `timing@0..3` select factory-burned MTP timing banks via DCS register `0x2f` (`07=60, 06=90, 05=120, 00=144 Hz`). Probing unlisted `0x2f` values (`01..04`, `11..13`) measured `144.12–144.28 Hz` on `PresentFence`, confirming no factory `>144 Hz` MTP bank exists in `RM692H5`.

### How `v2.0.0` Overclocks Hardware Scanout Safely
Using Raydium `RM692H5` vendor pages **`FE 40`** and **`FE D4`** while keeping `te-using-te-pin` enabled:

1. **Overclock Payload (`timing@4/5/6` `timing-switch-command` & `on-command`, inserted before final `FE 00`):**
   - `FE 40`, `6F 48` (adjusts internal timing divider from stock `0x61` to `0x48`)
   - `FE D4`, `14 00`, `1C 00`, `21 03`, `22 E0` (`0x03E0 = 992`), `23 03`, `24 E2` (`0x03E2 = 994`), `14 83` (commits frame timing override)
2. **Clean Down-Switch Restore (`timing@0..3` `timing-switch-command`):**
   - Prefix: `FE D4`, `14 00`, `1C 01`, `23 05`, `24 AF` (`0x05AF = 1455` stock)
   - Suffix (before `FE 00`): `FE 40`, `6F 61`
3. **Host DSI Timing & PHY Parameters (`timing@3..6`):**

| Node | Rate | `mdp-transfer-time-us` | `qcom,mdss-dsi-panel-phy-timings` | Measured `PresentFence` |
| --- | :---: | :---: | --- | --- |
| `timing@3` | `144 Hz` | `6235` | `002309091a180909090204001d0e` | `144.2 Hz` |
| `timing@4` | `165 Hz` | `5454` | `00280a0b27260a0b07020400241a` | **`167.33 Hz`** (`0` DSI errs) |
| `timing@5` | `185 Hz` | `4865` | `002b0c0c28260c0c08020400261a` | **`176.93 Hz`** (`0` DSI errs) |
| `timing@6` | `200 Hz` | `4500` | `00300c0d2a270d0d09020400291b` | Capped by same `FE 40/FE D4` (`~177 Hz`) |

Because `timing@4`, `timing@5`, and `timing@6` share the same `FE 40 / FE D4` register values, physical scanout peaks around `~177 Hz`—making **`165 Hz` (`167.33 Hz` physical)** the recommended daily sweet spot with clear hardware headroom, **`185 Hz`** stable at `~177 Hz`, and **`200 Hz`** marked **`[EXPERIMENTAL]`**.

---

## 3. On-Device Native C Patcher (`tools/dtbo_patcher.c`)

- **Zero External Tools:** Parses FDT blobs (`0xD00DFEED`, `>10I` header, aligned structure tokens + string table) directly in C, mutates `timing@0..3` + clones `timing@4..6` from live stock `timing@3`, re-serializes, and **re-parses every modified FDT in RAM** to verify structural validity.
- **Compiled Binary:** Android 31 AArch64 PIE ELF (`17,104` B, stripped, linked only against bionic `libc.so` + `libdl.so`).
- **Safety:** Refuses double-patching if `timing@4` already exists unless a SHA-256-verified clean stock backup is present in `/data/adb/nx789j_165hz_backup/`.

---

## 4. Systemless Software Stack

1. **SurfaceFlinger Offsets (`/vendor/etc/display/advanced_sf_offsets.xml`):** Read by `/system_ext/lib64/libcomposerextn.qti.so` (`vendor.display.target.version = 6`). Adds `fps="165"` (`SfDurationPercentage="171"`), `fps="185"` (`192%`), and `fps="200"` (`207%`) with `AppDuration="10333333"` (`~10.35–10.38 ms` SF budget).
2. **Thermal & Game Cap:** `thermallevel_to_fps.xml` lifts thermal levels `1–2` from `144` to `165` (levels `3–10` stock); `system.prop` sets `ro.surface_flinger.game_default_frame_rate_override=165`.
3. **120 Hz Third-Party App Bypass (`services.jar`):** `ScreenRefreshRateController.isNonStandardFpsMode()` flags `mode >= 4` and caps non-whitelisted apps to `120 Hz`. `service.sh` sets `Settings.System.lock_refresh_rate=1` **only** in active unlocked modes (`4=60–144`, `5=60–165`, `6=60–185`, `7=60–200`), keeping **Auto (`mode=0`)** strictly at `lock_refresh_rate=0` (`60–144 Hz`) and **Camera** at `60 Hz`.
