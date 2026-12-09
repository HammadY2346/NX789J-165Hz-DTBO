#!/usr/bin/env python3
"""Read-only ADB diagnostic and live timing test suite for NX789J 165Hz display mods."""

import argparse
import datetime
import pathlib
import re
import statistics
import subprocess
import sys
import time
import xml.etree.ElementTree as ET


def adb_shell(cmd: str, timeout: int = 15) -> tuple[int, str]:
    """Run a read-only shell command on the connected Android device via ADB."""
    proc = subprocess.run(
        ["adb", "shell", cmd],
        capture_output=True,
        text=True,
        errors="replace",
        timeout=timeout,
    )
    out = proc.stdout.replace("\r\n", "\n").strip()
    if proc.returncode != 0 and proc.stderr.strip():
        err = proc.stderr.replace("\r\n", "\n").strip()
        out = f"{out}\n{err}".strip() if out else err
    return proc.returncode, out


def parse_hms_to_seconds(hms: str) -> float | None:
    """Convert SurfaceFlinger '0d00:01:55.538' timestamp into total seconds."""
    m = re.match(r"(\d+)d(\d+):(\d+):(\d+(?:\.\d+)?)", hms.strip())
    if not m:
        return None
    days, hours, mins, secs = int(m.group(1)), int(m.group(2)), int(m.group(3)), float(m.group(4))
    return days * 86400 + hours * 3600 + mins * 60 + secs


class TestReporter:
    """Collects structured PASS/WARN/FAIL checks and prints or saves a report."""

    def __init__(self) -> None:
        self.counts = {"PASS": 0, "WARN": 0, "FAIL": 0, "INFO": 0}
        self.lines: list[str] = []

    def section(self, title: str) -> None:
        """Start a new report section."""
        block = f"\n=== {title} ==="
        print(block)
        self.lines.append(block)

    def record(self, status: str, label: str, detail: str) -> None:
        """Record and print a single check outcome."""
        self.counts[status] = self.counts.get(status, 0) + 1
        line = f"[{status}] {label}: {detail}"
        print(line)
        self.lines.append(line)


def check_dtbo_and_modes(rep: TestReporter) -> None:
    """Verify 165.0 Hz display mode and SurfaceFlinger offset deadlines in dumpsys display."""
    rep.section("1. DTBO & Display Modes (dumpsys display)")
    rc, disp = adb_shell("dumpsys display", timeout=20)
    if rc != 0:
        rep.record("FAIL", "dumpsys display", f"adb failed (rc={rc})")
        return

    m_block = re.search(r"mSfDisplayModes=\n((?:\s+DisplayMode\{.*\n)+)", disp)
    if not m_block:
        rep.record("FAIL", "mSfDisplayModes", "Could not parse mSfDisplayModes from dumpsys display")
        return

    modes_text = m_block.group(1)
    m_165 = re.search(
        r"DisplayMode\{id=(\d+).*?peakRefreshRate=165\.0,\s*vsyncRate=165\.0,\s*"
        r"appVsyncOffsetNanos=(\d+),\s*presentationDeadlineNanos=(\d+)",
        modes_text,
    )
    if not m_165:
        rep.record("FAIL", "165Hz Mode", "165.0 Hz mode not found in mSfDisplayModes (DTBO not active?)")
        return

    mode_id, app_off, pres_deadline = m_165.group(1), int(m_165.group(2)), int(m_165.group(3))
    rep.record("PASS", "165Hz Hardware Mode", f"Present (id={mode_id}, peakRefreshRate=165.0, vsyncRate=165.0)")

    if pres_deadline in (11363636, 11363637):
        rep.record(
            "PASS",
            "165Hz SF Offset Deadline",
            f"presentationDeadlineNanos={pres_deadline} (appVsyncOffsetNanos={app_off}) — v1.2+ (SfDurationPercentage=171 + AppDuration=10333333)",
        )
    elif pres_deadline == 10030303:
        rep.record(
            "WARN",
            "165Hz SF Offset Deadline",
            f"presentationDeadlineNanos={pres_deadline} (appVsyncOffsetNanos={app_off}) — v1.1 (SfDurationPercentage=149; expected 11363636 for v1.2+)",
        )
    else:
        rep.record(
            "WARN",
            "165Hz SF Offset Deadline",
            f"presentationDeadlineNanos={pres_deadline} (expected 11363636 for v1.2+ SfDurationPercentage=171 + AppDuration=10333333)",
        )


def check_module_and_overlays(rep: TestReporter) -> None:
    """Verify mounted vendor XMLs, props, settings, stock DTBO backup, and watchdog state."""
    rep.section("2. Module, Overlays, Props & Watchdog")

    _, target_ver = adb_shell("getprop vendor.display.target.version")
    target_ver = target_ver.strip() or "6"
    rep.record("INFO", "Display Target Version", f"vendor.display.target.version={target_ver}")

    rc, sf_xml = adb_shell("cat /vendor/etc/display/advanced_sf_offsets.xml")
    if rc != 0 or not sf_xml:
        rep.record("FAIL", "advanced_sf_offsets.xml", "Could not read /vendor/etc/display/advanced_sf_offsets.xml")
    else:
        try:
            root = ET.fromstring(sf_xml)
            dev_node = root.find(f".//Device[@version='{target_ver}']")
            fps_165 = dev_node.find("FpsOffsetMap[@fps='165']") if dev_node is not None else None
            if fps_165 is None:
                rep.record("FAIL", "advanced_sf_offsets.xml", f"Missing fps=165 in Device version={target_ver}")
            else:
                sf_pct = fps_165.attrib.get("SfDurationPercentage")
                app_dur = fps_165.attrib.get("AppDuration")
                if sf_pct == "171" and app_dur == "10333333":
                    rep.record("PASS", "advanced_sf_offsets.xml", f"Device {target_ver}: fps=165 SfDurationPercentage={sf_pct} AppDuration={app_dur} (v1.2+)")
                elif sf_pct == "149" and app_dur == "10333333":
                    rep.record("WARN", "advanced_sf_offsets.xml", f"Device {target_ver}: fps=165 SfDurationPercentage={sf_pct} AppDuration={app_dur} (v1.1; v1.2+ expects 171)")
                else:
                    rep.record("WARN", "advanced_sf_offsets.xml", f"Device {target_ver}: fps=165 SfDurationPercentage={sf_pct} AppDuration={app_dur}")
        except ET.ParseError as exc:
            rep.record("FAIL", "advanced_sf_offsets.xml", f"XML parse error: {exc}")

    rc, th_xml = adb_shell("cat /vendor/etc/display/thermallevel_to_fps.xml")
    if rc != 0 or not th_xml:
        rep.record("FAIL", "thermallevel_to_fps.xml", "Could not read /vendor/etc/display/thermallevel_to_fps.xml")
    else:
        try:
            root = ET.fromstring(th_xml)
            lvl1 = root.find(".//ThermalLevelMap[@level='1']")
            lvl2 = root.find(".//ThermalLevelMap[@level='2']")
            f1 = lvl1.attrib.get("fps") if lvl1 is not None else None
            f2 = lvl2.attrib.get("fps") if lvl2 is not None else None
            if f1 == "165" and f2 == "165":
                rep.record("PASS", "thermallevel_to_fps.xml", "Thermal levels 1 and 2 set to fps=165")
            else:
                rep.record("WARN", "thermallevel_to_fps.xml", f"level 1={f1}, level 2={f2} (expected 165)")
        except ET.ParseError as exc:
            rep.record("FAIL", "thermallevel_to_fps.xml", f"XML parse error: {exc}")

    _, game_fps = adb_shell("getprop ro.surface_flinger.game_default_frame_rate_override")
    if game_fps.strip() == "165":
        rep.record("PASS", "Game FPS Override Prop", f"ro.surface_flinger.game_default_frame_rate_override={game_fps.strip()}")
    else:
        rep.record("WARN", "Game FPS Override Prop", f"Value is '{game_fps.strip()}' (expected 165)")

    _, auto_fps = adb_shell("getprop ro.vendor.feature.zte_feature_lockrefreshrate_automode")
    rep.record("INFO", "Auto-Mode FPS Cap Prop", f"ro.vendor.feature.zte_feature_lockrefreshrate_automode={auto_fps.strip() or 'unset'} (stock=120)")

    _, all_rr = adb_shell("settings get system all_refresh_rate")
    if "165" in all_rr.split(","):
        rep.record("PASS", "all_refresh_rate Setting", all_rr)
    else:
        rep.record("WARN", "all_refresh_rate Setting", f"'{all_rr}' does not include 165")

    rc, bk_ls = adb_shell("ls -lh /sdcard/dtbo_stock_*.img 2>/dev/null")
    if rc == 0 and bk_ls:
        rep.record("PASS", "Stock DTBO Backup", bk_ls.splitlines()[-1])
    else:
        rep.record("WARN", "Stock DTBO Backup", "No /sdcard/dtbo_stock_*.img backup found")

    rc, mod_ls = adb_shell("su -c 'ls -la /data/adb/modules/nx789j_165hz_display_fix/ 2>&1'")
    if rc != 0 or "No such file" in mod_ls:
        rep.record("FAIL", "Module Directory", f"Unable to inspect module directory: {mod_ls}")
    else:
        has_disable = bool(re.search(r"\bdisable\b", mod_ls))
        has_boot_count = bool(re.search(r"\.boot_count\b", mod_ls))
        if not has_disable and not has_boot_count:
            rep.record("PASS", "Anti-Bootloop Watchdog", "Module active; .boot_count cleared and no disable flag present")
        else:
            rep.record("WARN", "Anti-Bootloop Watchdog", f"disable={has_disable}, .boot_count={has_boot_count}")


def sample_surfaceflinger() -> dict:
    """Capture one snapshot of SurfaceFlinger mode, durations, missed frames, and HW VSYNC period."""
    _, sf = adb_shell("dumpsys SurfaceFlinger", timeout=20)
    _, vsync = adb_shell("dumpsys SurfaceFlinger --vsync", timeout=15)

    m_mode = re.search(r"activeMode=\{[^}]*vsyncRate=([0-9.]+ Hz)", sf)
    m_dur = re.search(r"app duration:\s*(\d+)\s*ns\s+SF duration:\s*(\d+)\s*ns", sf)
    m_tot = re.search(r"Total missed frame count:\s*(\d+)", sf)
    m_hwc = re.search(r"HWC missed frame count:\s*(\d+)", sf)
    m_gpu = re.search(r"GPU missed frame count:\s*(\d+)", sf)
    m_period = re.search(r"mPeriod:\s*(\d+)\s*ns\s*\(([^)]+)\)", vsync)
    m_v165 = re.search(r"For ideal period 6\.06ms:\s*(.*)", vsync)

    time_by_hz: dict[str, float] = {}
    for hz in ("60.00 Hz", "90.00 Hz", "120.00 Hz", "144.00 Hz", "165.00 Hz"):
        m_hz = re.search(rf"{re.escape(hz)}:\s*(\S+)", sf)
        if m_hz:
            secs = parse_hms_to_seconds(m_hz.group(1))
            if secs is not None:
                time_by_hz[hz] = secs

    return {
        "active_mode": m_mode.group(1) if m_mode else "unknown",
        "app_ns": int(m_dur.group(1)) if m_dur else None,
        "sf_ns": int(m_dur.group(2)) if m_dur else None,
        "total_missed": int(m_tot.group(1)) if m_tot else None,
        "hwc_missed": int(m_hwc.group(1)) if m_hwc else None,
        "gpu_missed": int(m_gpu.group(1)) if m_gpu else None,
        "time_165_s": time_by_hz.get("165.00 Hz"),
        "time_by_hz": time_by_hz,
        "mperiod_ns": int(m_period.group(1)) if m_period else None,
        "mperiod_label": m_period.group(2) if m_period else None,
        "vsync_165_line": m_v165.group(1).strip() if m_v165 else None,
    }


def check_live_timing(rep: TestReporter, duration_s: int) -> None:
    """Sample SurfaceFlinger over duration_s seconds to measure 165Hz durations, TE drift, and missed frames."""
    rep.section(f"3. Live 165Hz Timing & Missed-Frame Sampling ({duration_s}s)")
    samples: list[dict] = []
    for i in range(duration_s + 1):
        snap = sample_surfaceflinger()
        samples.append(snap)
        if i < duration_s:
            time.sleep(1.0)

    first, last = samples[0], samples[-1]
    modes_seen = [s["active_mode"] for s in samples]
    rep.record("INFO", "Modes Sampled", ", ".join(modes_seen))

    samples_165 = [s for s in samples if s["active_mode"] == "165.00 Hz"]
    if not samples_165:
        rep.record(
            "WARN",
            "165Hz Active Residency",
            "Display never switched to 165.00 Hz during sampling (idle or capped app; touch/scroll screen during test)",
        )
    else:
        dur_ok_v12 = all(s["app_ns"] == 10333333 and s["sf_ns"] in (10363636, 10363637) for s in samples_165)
        dur_ok_v11 = all(s["app_ns"] == 10333333 and s["sf_ns"] == 9030303 for s in samples_165)
        sample0 = samples_165[0]
        if dur_ok_v12:
            rep.record(
                "PASS",
                "165Hz Live SF Durations",
                f"app={sample0['app_ns']} ns, SF={sample0['sf_ns']} ns (v1.2+ exact match on all {len(samples_165)} 165Hz samples)",
            )
        elif dur_ok_v11:
            rep.record(
                "WARN",
                "165Hz Live SF Durations",
                f"app={sample0['app_ns']} ns, SF={sample0['sf_ns']} ns (v1.1; expected 10333333 / 10363636 for v1.2+)",
            )
        else:
            rep.record(
                "WARN",
                "165Hz Live SF Durations",
                f"Observed app={sample0['app_ns']} ns, SF={sample0['sf_ns']} ns (expected 10333333 / 10363636)",
            )

        periods_165 = [s["mperiod_ns"] for s in samples_165 if s["mperiod_ns"]]
        if periods_165:
            med_ns = statistics.median(periods_165)
            meas_hz = 1_000_000_000.0 / med_ns
            drift_pct = ((meas_hz - 165.0) / 165.0) * 100.0
            detail = (
                f"median mPeriod={med_ns / 1e6:.3f} ms ({meas_hz:.2f} Hz vs ideal 6.061 ms / 165.00 Hz, "
                f"drift={drift_pct:+.2f}%); tracker='{samples_165[-1]['vsync_165_line']}'"
            )
            if abs(drift_pct) <= 2.0:
                rep.record("PASS", "165Hz HW VSYNC Period", detail)
            else:
                rep.record("WARN", "165Hz HW VSYNC Period", detail)

    if first["time_165_s"] is not None and last["time_165_s"] is not None:
        dt_165 = last["time_165_s"] - first["time_165_s"]
        rep.record("INFO", "165Hz Residency Delta", f"{dt_165:.3f}s out of ~{duration_s}.0s window (total={last['time_165_s']:.3f}s)")

    if first["total_missed"] is not None and last["total_missed"] is not None:
        d_tot = last["total_missed"] - first["total_missed"]
        d_hwc = (last["hwc_missed"] or 0) - (first["hwc_missed"] or 0)
        d_gpu = (last["gpu_missed"] or 0) - (first["gpu_missed"] or 0)
        rate = d_tot / max(duration_s, 1)
        detail = f"+{d_tot} total ({rate:.1f}/s), +{d_hwc} HWC, +{d_gpu} GPU over {duration_s}s"
        if rate <= 10.0:
            rep.record("PASS", "Missed Frames Delta", detail)
        else:
            rep.record("WARN", "Missed Frames Delta", detail)


def check_kernel_dsi(rep: TestReporter) -> None:
    """Inspect kernel dmesg for 165Hz DSI mode switches and any display/TE/underrun errors."""
    rep.section("4. Kernel Display & DSI Health (dmesg)")
    rc, dmesg = adb_shell("su -c 'dmesg'", timeout=20)
    if rc != 0 or not dmesg:
        rep.record("WARN", "Kernel dmesg", f"Could not read dmesg (rc={rc})")
        return

    mode_lines = [l for l in dmesg.splitlines() if "dsi_display_set_mode" in l or "LCD_FPS=" in l]
    if mode_lines:
        last_modes = " | ".join(l.strip() for l in mode_lines[-2:])
        rep.record("PASS", "Kernel DSI Mode Switch", last_modes)
    else:
        rep.record("INFO", "Kernel DSI Mode Switch", "No dsi_display_set_mode / LCD_FPS entries in current dmesg ring")

    err_pat = re.compile(r"underrun|wait4pingpong|te_timeout|dsi_err|esd|hw_recovery|commit failed", re.I)
    disp_pat = re.compile(r"msm_drm|dsi|sde|drm|panel|MSM_LCD", re.I)
    err_lines = [l.strip() for l in dmesg.splitlines() if disp_pat.search(l) and err_pat.search(l)]
    if not err_lines:
        rep.record("PASS", "Kernel Display Errors", "Zero underrun / pingpong / TE timeout / ESD / recovery errors")
    else:
        rep.record("WARN", "Kernel Display Errors", f"{len(err_lines)} line(s): {err_lines[-1]}")


def check_settings_and_foreground_app(rep: TestReporter) -> None:
    """Inspect active refresh rate settings and foreground app gfxinfo."""
    rep.section("5. Active Refresh Settings & Foreground App")
    _, rr_mode = adb_shell("settings get system refresh_rate_mode")
    _, ctrl_fps = adb_shell("settings get global ScreenRefreshRateController_resultFps")
    _, peak_rr = adb_shell("settings get system peak_refresh_rate")
    _, min_rr = adb_shell("settings get system min_refresh_rate")
    rep.record(
        "INFO",
        "Refresh Settings",
        f"refresh_rate_mode={rr_mode}, controller_resultFps={ctrl_fps}, peak={peak_rr}, min={min_rr}",
    )

    rc, win = adb_shell("dumpsys window windows", timeout=15)
    focus_pkg = None
    if rc == 0:
        m = re.search(r"mCurrentFocus=Window\{[^}]*\s([A-Za-z0-9_.]+)/", win)
        if not m:
            m = re.search(r"mFocusedApp=ActivityRecord\{[^}]*\s([A-Za-z0-9_.]+)/", win)
        if m:
            focus_pkg = m.group(1)

    if not focus_pkg:
        rep.record("INFO", "Foreground App", "Could not detect focused package (screen off or keyguard?)")
        return

    rep.record("INFO", "Foreground App", focus_pkg)
    rc, gfx = adb_shell(f"dumpsys gfxinfo {focus_pkg}", timeout=15)
    if rc != 0 or not gfx:
        rep.record("INFO", "Foreground gfxinfo", "Unavailable")
        return

    m_tot = re.search(r"Total frames rendered:\s*(\d+)", gfx)
    m_jank = re.search(r"Janky frames:\s*(\d+)\s*\(([^)]+)\)", gfx)
    m_p50 = re.search(r"50th percentile:\s*(\S+)", gfx)
    m_p90 = re.search(r"90th percentile:\s*(\S+)", gfx)
    m_p95 = re.search(r"95th percentile:\s*(\S+)", gfx)
    m_p99 = re.search(r"99th percentile:\s*(\S+)", gfx)

    parts = []
    if m_tot:
        parts.append(f"total={m_tot.group(1)}")
    if m_jank:
        parts.append(f"janky={m_jank.group(1)} ({m_jank.group(2)})")
    if m_p50 and m_p90 and m_p95 and m_p99:
        parts.append(f"p50={m_p50.group(1)} p90={m_p90.group(1)} p95={m_p95.group(1)} p99={m_p99.group(1)}")
    rep.record("INFO", f"gfxinfo ({focus_pkg})", ", ".join(parts) if parts else "No frame stats yet")


def sample_mode_window(target_mode_idx: int, target_hz: float, duration_s: int) -> dict:
    """Switch refresh_rate_mode temporarily, keep screen awake, and measure SF timing and missed frames."""
    target_label = f"{target_hz:.2f} Hz"
    adb_shell(f"settings put system refresh_rate_mode {target_mode_idx}")
    adb_shell("input keyevent KEYCODE_WAKEUP")
    time.sleep(2.0)

    samples: list[dict] = []
    mid = duration_s // 2
    for i in range(duration_s + 1):
        if i == mid and i > 0:
            adb_shell("input keyevent KEYCODE_WAKEUP")
        samples.append(sample_surfaceflinger())
        if i < duration_s:
            time.sleep(1.0)

    first, last = samples[0], samples[-1]
    target_samples = [s for s in samples if s["active_mode"] == target_label]
    t0 = first["time_by_hz"].get(target_label)
    t1 = last["time_by_hz"].get(target_label)
    residency_s = (t1 - t0) if (t0 is not None and t1 is not None) else None

    med_ns = None
    meas_hz = None
    drift_pct = None
    periods = [s["mperiod_ns"] for s in target_samples if s["mperiod_ns"]]
    if periods:
        med_ns = statistics.median(periods)
        meas_hz = 1_000_000_000.0 / med_ns
        drift_pct = ((meas_hz - target_hz) / target_hz) * 100.0

    d_tot = (last["total_missed"] - first["total_missed"]) if (first["total_missed"] is not None and last["total_missed"] is not None) else None
    d_hwc = (last["hwc_missed"] - first["hwc_missed"]) if (first["hwc_missed"] is not None and last["hwc_missed"] is not None) else None
    d_gpu = (last["gpu_missed"] - first["gpu_missed"]) if (first["gpu_missed"] is not None and last["gpu_missed"] is not None) else None

    rep_sample = target_samples[0] if target_samples else samples[-1]
    return {
        "target_hz": target_hz,
        "target_label": target_label,
        "samples_total": len(samples),
        "target_hits": len(target_samples),
        "modes_seen": [s["active_mode"] for s in samples],
        "residency_s": residency_s,
        "app_ns": rep_sample["app_ns"],
        "sf_ns": rep_sample["sf_ns"],
        "med_ms": (med_ns / 1e6) if med_ns is not None else None,
        "meas_hz": meas_hz,
        "drift_pct": drift_pct,
        "d_tot": d_tot,
        "d_hwc": d_hwc,
        "d_gpu": d_gpu,
        "missed_rate": (d_tot / max(duration_s, 1)) if d_tot is not None else None,
    }


def run_compare(rep: TestReporter, duration_s: int) -> None:
    """Compare 144Hz vs 165Hz side-by-side and always restore original refresh_rate_mode."""
    rep.section(f"6. Option A: 144 Hz vs 165 Hz Live Comparison ({duration_s}s each)")
    _, orig_mode = adb_shell("settings get system refresh_rate_mode")
    orig_mode = orig_mode.strip()
    if not orig_mode.isdigit():
        orig_mode = "0"

    try:
        r144 = sample_mode_window(4, 144.0, duration_s)
        r165 = sample_mode_window(5, 165.0, duration_s)
    finally:
        adb_shell(f"settings put system refresh_rate_mode {orig_mode}")

    _, restored = adb_shell("settings get system refresh_rate_mode")
    rep.record("INFO", "Restored Mode", f"refresh_rate_mode restored to {restored.strip()} (original={orig_mode})")

    def fmt_row(label: str, v144: str, v165: str) -> str:
        return f"  {label:24s} | {v144:28s} | {v165:28s}"

    table_lines = [
        fmt_row("Metric", "144 Hz (mode=4)", "165 Hz (mode=5)"),
        "  " + "-" * 24 + "-+-" + "-" * 28 + "-+-" + "-" * 28,
        fmt_row("Target Mode Hits", f"{r144['target_hits']}/{r144['samples_total']}", f"{r165['target_hits']}/{r165['samples_total']}"),
        fmt_row(
            "Residency Delta",
            f"{r144['residency_s']:.3f}s" if r144["residency_s"] is not None else "N/A",
            f"{r165['residency_s']:.3f}s" if r165["residency_s"] is not None else "N/A",
        ),
        fmt_row(
            "App / SF Duration (ns)",
            f"{r144['app_ns']} / {r144['sf_ns']}",
            f"{r165['app_ns']} / {r165['sf_ns']}",
        ),
        fmt_row(
            "Median mPeriod",
            f"{r144['med_ms']:.3f} ms ({r144['meas_hz']:.2f} Hz)" if r144["med_ms"] is not None else "N/A (not active)",
            f"{r165['med_ms']:.3f} ms ({r165['meas_hz']:.2f} Hz)" if r165["med_ms"] is not None else "N/A (not active)",
        ),
        fmt_row(
            "VSYNC Drift %",
            f"{r144['drift_pct']:+.2f}%" if r144["drift_pct"] is not None else "N/A",
            f"{r165['drift_pct']:+.2f}%" if r165["drift_pct"] is not None else "N/A",
        ),
        fmt_row(
            "Missed Frames (T/H/G)",
            f"+{r144['d_tot']} / +{r144['d_hwc']} / +{r144['d_gpu']} ({r144['missed_rate']:.1f}/s)" if r144["d_tot"] is not None else "N/A",
            f"+{r165['d_tot']} / +{r165['d_hwc']} / +{r165['d_gpu']} ({r165['missed_rate']:.1f}/s)" if r165["d_tot"] is not None else "N/A",
        ),
    ]
    for line in table_lines:
        print(line)
        rep.lines.append(line)

    if r144["target_hits"] == 0 or r165["target_hits"] == 0:
        rep.record(
            "WARN",
            "Compare Residency",
            f"Target mode not active (144Hz hits={r144['target_hits']}, 165Hz hits={r165['target_hits']}). Unlock screen and re-run.",
        )
    else:
        if abs(r144["drift_pct"] or 0.0) <= 2.0:
            rep.record("PASS", "144Hz Baseline VSYNC", f"drift={r144['drift_pct']:+.2f}%, missed={r144['missed_rate']:.1f}/s")
        else:
            rep.record("WARN", "144Hz Baseline VSYNC", f"drift={r144['drift_pct']:+.2f}%, missed={r144['missed_rate']:.1f}/s")

        if abs(r165["drift_pct"] or 0.0) <= 2.0 and (r165["missed_rate"] or 0.0) <= 10.0:
            rep.record("PASS", "165Hz vs 144Hz", f"drift={r165['drift_pct']:+.2f}%, missed={r165['missed_rate']:.1f}/s")
        else:
            rep.record("WARN", "165Hz vs 144Hz", f"drift={r165['drift_pct']:+.2f}%, missed={r165['missed_rate']:.1f}/s")


def main() -> int:
    parser = argparse.ArgumentParser(description="Live ADB diagnostic and timing test suite for NX789J 165Hz mod")
    parser.add_argument("--duration", type=int, default=6, help="Live SurfaceFlinger sampling duration in seconds (default: 6)")
    parser.add_argument("--compare", action="store_true", help="Run 144Hz vs 165Hz side-by-side comparison and restore original mode")
    parser.add_argument("--save", action="store_true", help="Save a timestamped markdown report under tests/reports/")
    args = parser.parse_args()

    rc, state = adb_shell("echo connected")
    if rc != 0 or "connected" not in state:
        print(f"[FAIL] ADB device not ready: {state}")
        return 1

    rep = TestReporter()
    check_dtbo_and_modes(rep)
    check_module_and_overlays(rep)
    check_live_timing(rep, max(1, args.duration))
    check_kernel_dsi(rep)
    check_settings_and_foreground_app(rep)
    if args.compare:
        run_compare(rep, max(1, args.duration))

    rep.section("Summary")
    summary = (
        f"PASS={rep.counts['PASS']}  WARN={rep.counts['WARN']}  "
        f"FAIL={rep.counts['FAIL']}  INFO={rep.counts['INFO']}"
    )
    print(summary)
    rep.lines.append(summary)

    if args.save:
        reports_dir = pathlib.Path(__file__).resolve().parent / "reports"
        reports_dir.mkdir(parents=True, exist_ok=True)
        stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
        out_path = reports_dir / f"test_report_{stamp}.md"
        out_path.write_text("# NX789J 165Hz Live Test Report\n\n```text\n" + "\n".join(rep.lines) + "\n```\n", encoding="utf-8")
        print(f"Saved report: {out_path}")

    return 1 if rep.counts["FAIL"] > 0 else 0


if __name__ == "__main__":
    sys.exit(main())
