# How it works

## The panel

The RedMagic 10 Pro / 10S Pro uses a **Raydium RM692H5** DDIC panel
(`BF237_RM692H5_6P8_DEV0/DEV1_DSC_CMD`), 1216×2688, DSC 8bpp, driven **command
mode** (`dsi_cmd_mode`) off a Snapdragon 8 Elite (SM8750, SoC id `0x26a`). Both
`NX789J` and RedMagic 11 Pro (`NX809J`) use the same `RM692H5` family, where stock
firmware exposes modes up to 144 Hz in software while ZTE caps third-party apps
at 120 Hz. *(See Part 2, Section 4 for hardware DDIC TE testing showing why `165 Hz`
is software/cosmetic only on `RM692H5` while true `~144.2 Hz` across apps is achievable.)*

## Stock timings

The panel node's `qcom,mdss-dsi-display-timings` ships four modes, all with the
same MDP transfer time:

| timing | framerate | transfer-time | h-back / h-front porch |
|--------|-----------|---------------|------------------------|
| @0 | 60 Hz  | `0x185b` (6235 µs) | 272 / 248 |
| @1 | 90 Hz  | `0x185b` | 128 / 108 |
| @2 | 120 Hz | `0x185b` | 60 / 32 |
| @3 | 144 Hz | `0x185b` | 12 / 8 |

For a command-mode panel the refresh is paced by the MDP transfer time / DSI clock,
not by a video-mode pixel clock, so adding a faster mode is mostly a matter of the
`transfer-time-us` value plus the `framerate` label.

## The edit

A new **`timing@4`** is cloned from the 144 Hz `timing@3`, changing only three
fields:

| field | 144 Hz | 165 Hz |
|-------|--------|--------|
| `qcom,mdss-dsi-panel-framerate` | `0x90` (144) | `0xa5` (165) |
| `qcom,mdss-mdp-transfer-time-us` | `0x185b` (6235) | `0x1542` (5442) |
| `cell-index` | `0x3` | `0x4` |

5442 µs comes from `6235 × 144/165 ≈ 5442`; it must be below 6060 µs
(= 1/165 s) for the DSI link to sustain 165. Everything else — DSC config,
`phy-timings`, porches, on-command init — is left identical to the stock 144 Hz mode.

This is applied to **both** the DEV0 and DEV1 panel variants, in every overlay that
contains the RM692H5 primary panel (the bootloader selects one by `board-id`). The
DTBO container is then rebuilt with corrected entry offsets/sizes. Built separately
from the A15 and A16 stock dtbos, because the DEV1 block and other overlays differ
between firmwares.

## Verification

After flashing and selecting 165, SurfaceFlinger and `msm_drm` confirm the SoC display pipeline runs in `165 Hz` mode (`5442 µs` transfer time):

```
activeMode = {id=1, resolution=1216x2688, vsyncRate=165.00 Hz}
peak-refresh-rate : 165.00 Hz
FPS min:165 max:165 cur:165   TransferTime: 5442us
v_total: 2760  h_total: 1244  clk: 566517
```

Panel clock math: `566517 kHz / (2760 × 1244) = 165.0 Hz`, and the active `TransferTime` is the injected 5442 µs. *(See Part 2, Section 4 below for why the physical DDIC TE pin still paces actual output at `~144.2 Hz`.)*


---

## Part 2: Display Pipeline Discoveries & Software Fixes (`v1.2`–`v1.3`)

Live reverse-engineering on `RedMagicOS11.0.9MR` and `11.0.14MR` (`NX789J`, `vendor.display.target.version = 6`) uncovered why flashing `dtbo_165.img` alone still left late frames and `120 Hz` app caps, along with exact measurements of how the `RM692H5` DDIC behaves at `165 Hz`.

### 1. SurfaceFlinger Offset Tuning (`libcomposerextn.qti.so` & `advanced_sf_offsets.xml`)

- Disassembly of `/system_ext/lib64/libcomposerextn.qti.so` confirmed SurfaceFlinger actively reads `/vendor/etc/display/advanced_sf_offsets.xml` for `<Device version="6">` (`vendor.display.target.version = 6`).
- Stock firmware stops at `fps="144" SfDurationPercentage="149" AppDuration="10333333"`.
- For `fps="165"`, setting **`SfDurationPercentage="171"`** and **`AppDuration="10333333"`** yields `~10.36 ms` SF budget (`presentationDeadlineNanos = 11363637`, `appVsyncOffsetNanos = 3545454`), matching stock `144 Hz`'s `10.35 ms` SF budget (`10347222 ns`).

Side-by-side live measurement (`tests/test_165hz.py --compare --duration 6`, 7/7 mode hits each):

| Metric | Stock `144 Hz` (`mode=4`) | Tuned `165 Hz` (`mode=5`, `v1.2+`) |
|--------|---------------------------|------------------------------------|
| App / SF Duration | `10.33 ms` / `10.35 ms` | `10.33 ms` / `10.36 ms` |
| Missed Frames (6s active) | `+2 total` (`0.3/s`, `+2 HWC`, `+1 GPU`) | `+2 total` (`0.3/s`, `+2 HWC`, `+1 GPU`) |
| Kernel DSI Errors (`dmesg`) | `0` | `0` |

### 2. Thermal Ceiling & Game Frame Rate Override

- `/vendor/etc/display/thermallevel_to_fps.xml` caps thermal levels `1` and `2` at `144` on stock. The module raises levels `1` and `2` to `165` while leaving thermal throttling steps `3–10` (`120 / 90 / 60 Hz`) untouched.
- `system.prop` sets `ro.surface_flinger.game_default_frame_rate_override=165` (stock = `144`).

### 3. Bypassing RedMagicOS's `120 Hz` Third-Party App Cap (`services.jar`)

Even with `165 Hz` selected in Display Settings (`refresh_rate_mode = 5`), third-party apps (e.g., Refresh Rate Checker) and custom launchers (`OneUIHome`) were capped at `120.00 Hz` while `com.android.settings` ran at `165.00 Hz`. Disassembling `ScreenRefreshRateController` and `GlobalSettingFpsController` inside `/system/framework/services.jar` revealed why:

1. `ScreenRefreshRateController.isNonStandardFpsMode()` returns `true` for both `mode = 4` (`144 Hz`) and `mode = 5` (`165 Hz`).
2. `ScreenRefreshRateController.getSettingsFpsByTopPackage()` checks `isNonStandardFpsMode()` and returns a hardcoded `120` for any package not in `ScreenRefreshRateUtils.sNonStandardHighestFpsPkgList`.
3. **Native safe bypass:** `GlobalSettingFpsController$SettingsObserver` actively monitors `Settings.System.lock_refresh_rate` (`0` = off, `1` = on). When `lock_refresh_rate = 1` and `refresh_rate_mode = 5` (`sSettingFps = 165`), `processAppForeground()` takes `processLockedState()`, sending `165 Hz` directly to `SurfaceControl` for third-party apps and launchers while keeping Camera and low-FPS package types at `60 Hz` and preserving AOD / thermal / power-save behavior — zero `/system/framework/services.jar` edits required.
4. **Auto-mode guardrail:** Because `GlobalSettingFpsController.convertModeToValue(0)` locks Auto mode to `sLockRRValue` (`120 Hz`) whenever `lock_refresh_rate == 1`, `service.sh`'s Smart Auto Watcher sets `lock_refresh_rate = 1` **only** when `refresh_rate_mode == 5` (`165 Hz`) and forces `lock_refresh_rate = 0` + `peak_refresh_rate = 144.0` when **Auto (`mode = 0`)** is active.

### 4. Hardware TE Engineering Note on `RM692H5` (`~144.2 Hz` Physical Ceiling)

- **DCS Register Reality (`2f 00`):** Inspecting `dtbo_165.img` at the DCS command level showed that `timing@4` (`165 Hz`, `5442 µs`) sends the exact same 522-byte `qcom,mdss-dsi-timing-switch-command` (`fe 00`, `2f 00`, Raydium `fe 5a` / `fe 5b`) as `timing@3` (`144 Hz`, `6235 µs`).
- **Live Output Measurement:** On `NX789J` (`RedMagicOS11.0.14MR`) with `v1.3.0-aio` active (`refresh_rate_mode=5`, `lock_refresh_rate=1`, `resultFps=165`, `SurfaceFlinger activeMode = 165.00 Hz`, `TransferTime = 5442us`), live Choreographer/frame-rate measurement (`Current settings: 165Hz`) records **`143.8–144.9 Hz` (`144.3 Hz` average)**.
- **Cross-Device Confirmation (`NX809J`):** Binary inspection of `KahramanEdit/NX809J-165Hz-DTBO` (`v2.0` `dtbo_a_165hz.img`, `BF375_RM692H5_6P8_MAGIC_DSC_CMD`) shows the exact same 3-field edit (`timing@3` `6235 µs` → `timing@4` `5454 µs`, `999`-byte `2f 00` command unchanged), and RedMagic 11 Pro users independently observed the exact same `~144 Hz` physical output ceiling.
- **Exhaustive `0x2f` Bank Probing on `RM692H5` (`NX789J`):** To test whether `RM692H5` contains any hidden factory MTP bank above `144 Hz`, all unlisted `0x2f` slot values (`01–04` and `11–13`) were patched strictly inside `timing@4`'s `qcom,mdss-dsi-timing-switch-command` and measured live on-device at `165.00 Hz` (`TransferTime: 5442us`, `dmesg_errs: 0`):
  - `2f 01`: `PresentFence` `144.16 Hz` (`6.937 ms`, `n=189`)
  - `2f 02`: `PresentFence` `144.28 Hz` (`6.931 ms`, `n=188`, `gfx_hz 165.0 Hz`)
  - `2f 03`: `PresentFence` `144.23 Hz` (`6.933 ms`, `n=188`)
  - `2f 04`: `gfxinfo` `144.26 Hz` (`6.932 ms`, `n=119`)
  - `2f 11`: `PresentFence` `144.12 Hz` (`6.938 ms`, `n=164`)
  - `2f 12`: `PresentFence` `144.17 Hz` (`6.936 ms`, `n=182`)
  - `2f 13`: `PresentFence` `144.14 Hz` (`6.938 ms`, `n=189`, `gfx_hz 165.0 Hz`)
- **Cross-Check Against RedMagic 12 Pro+ (`RedMagicOS 12.0.21` `dtbo.img`):** Inspection of RedMagic 12 Pro+ firmware shows BOE `BF491` + a newer **Raydium `RM692M0`** DDIC (`BF491_RM692M0_6P85_MAGIC12_DSC_CMD`), whose `timing-switch-command` uses only `fe 00`, `2f <bank>` (`60=15`, `90=14`, `120=00`, `144=11`, `165=12`, `185=13`) and whose `163`-command `on-command` differs by just one command (`2f 12` vs `2f 13`) between `165 Hz` and `185 Hz`, with an incompatible private `fe` page map. This proves Raydium bakes refresh-rate profiles into factory MTP silicon rather than DTBO timing math.
- **Why (`RM692H5` Hardware Ceiling):** Because `RM692H5` operates in `dsi_cmd_mode` with `qcom,mdss-dsi-te-using-te-pin = true`, HWComposer waits on the DDIC's physical TE pin. Since `RM692H5` has no factory MTP bank above `144 Hz`, **`165 Hz` is purely cosmetic/software-side at the physical panel level**, while `lock_refresh_rate=1` still gives third-party apps a genuine upgrade from ZTE's **`120 Hz` cap** to the panel's true **`~144.2 Hz`** hardware limit (`0.3/s` missed frames, `0` kernel DSI errors). Undocumented Raydium vendor pages (`fe 34 / 5a / 5b / d2`) are intentionally left untouched for OLED panel safety.
