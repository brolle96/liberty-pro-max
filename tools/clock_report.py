#!/usr/bin/env python3
"""Align chase .frames passes with tools/thermal CPU/GPU clock logs and compute clock-normalized FPS."""
import os
import re
import statistics
import sys


def load_thermal(path):
    rows = []
    if not os.path.exists(path):
        return rows
    with open(path) as f:
        for line in f:
            parts = line.split()
            if len(parts) < 5:
                continue
            try:
                rec = {
                    "t": float(parts[0]),
                    "state": parts[1],
                    "cpu_c": float(parts[2]),
                    "gpu_c": float(parts[3]),
                    "any_c": float(parts[4]),
                    "p_mhz": float(parts[5]) if len(parts) >= 12 else 0.0,
                    "p_act": float(parts[6]) if len(parts) >= 12 else 0.0,
                    "e_mhz": float(parts[7]) if len(parts) >= 12 else 0.0,
                    "e_act": float(parts[8]) if len(parts) >= 12 else 0.0,
                    "gpu_mhz": float(parts[9]) if len(parts) >= 12 else 0.0,
                    "gpu_act": float(parts[10]) if len(parts) >= 12 else 0.0,
                    "gpu_w": float(parts[11]) if len(parts) >= 12 else 0.0,
                }
                rows.append(rec)
            except ValueError:
                pass
    return rows


def load_frames(path):
    passes = {}
    summaries = {}
    with open(path) as f:
        for line in f:
            if line.startswith("#"):
                m = re.search(r"pass (\d+): (\d+) frames in ([\d.]+) s, ([\d.]+) fps; ms p50 ([\d.]+) p99 ([\d.]+).*?over 33\.4 (\d+)", line)
                if m:
                    p = int(m.group(1))
                    summaries[p] = {
                        "frames": int(m.group(2)),
                        "secs": float(m.group(3)),
                        "fps": float(m.group(4)),
                        "p50": float(m.group(5)),
                        "p99": float(m.group(6)),
                        "over33": int(m.group(7)),
                    }
                continue
            parts = line.split()
            if len(parts) >= 2:
                ms = float(parts[0])
                p = int(parts[1])
                passes.setdefault(p, []).append(ms)
    return passes, summaries


def analyze_run(base_path):
    frames_path = base_path + ".frames"
    thermal_path = base_path + ".thermal"
    if not os.path.exists(frames_path):
        print(f"Missing {frames_path}", file=sys.stderr)
        return []
    passes, summaries = load_frames(frames_path)
    therm = load_thermal(thermal_path)
    # Report() writes .frames right at the end of the final pass and immediately calls _Exit(0).
    t_end = os.path.getmtime(frames_path)
    pass_ids = sorted(passes.keys())
    durations = {p: sum(passes[p]) / 1000.0 for p in pass_ids}
    total_dur = sum(durations.values())
    t_cur = t_end - total_dur

    out = []
    for p in pass_ids:
        dur = durations[p]
        t0, t1 = t_cur, t_cur + dur
        t_cur = t1
        # Include thermal samples whose 1s interval falls inside [t0, t1]
        win = [r for r in therm if (t0 + 0.5) <= r["t"] <= (t1 + 0.5)]
        if not win and therm:
            win = [r for r in therm if t0 <= r["t"] <= t1 + 1.5]
        s = summaries.get(p, {})
        ms_list = passes[p]
        fps = s.get("fps", len(ms_list) / dur if dur > 0 else 0.0)
        mean_ms = 1000.0 / fps if fps > 0 else 0.0
        p50 = s.get("p50", statistics.median(ms_list))
        p99 = s.get("p99", sorted(ms_list)[int(0.99 * (len(ms_list) - 1))])
        over33 = s.get("over33", sum(1 for x in ms_list if x > 33.4))

        def avg(key):
            return sum(r[key] for r in win) / len(win) if win else 0.0

        states = {}
        for r in win:
            states[r["state"]] = states.get(r["state"], 0) + 1
        dom_state = max(states, key=states.get) if states else "?"

        p_mhz = avg("p_mhz")
        e_mhz = avg("e_mhz")
        gpu_mhz = avg("gpu_mhz")
        p_act = avg("p_act")
        gpu_act = avg("gpu_act")
        gpu_w = avg("gpu_w")
        cpu_c = avg("cpu_c")
        fps_per_pghz = fps / (p_mhz / 1000.0) if p_mhz > 0 else 0.0
        fps_per_gghz = fps / (gpu_mhz / 1000.0) if gpu_mhz > 0 else 0.0
        mcyc_per_frame = mean_ms * (p_mhz / 1000.0) if p_mhz > 0 else 0.0

        out.append({
            "run": os.path.basename(base_path),
            "pass": p,
            "fps": fps,
            "p50": p50,
            "p99": p99,
            "over33": over33,
            "state": dom_state,
            "cpu_c": cpu_c,
            "p_mhz": p_mhz,
            "p_act": p_act,
            "e_mhz": e_mhz,
            "gpu_mhz": gpu_mhz,
            "gpu_act": gpu_act,
            "gpu_w": gpu_w,
            "fps_per_pghz": fps_per_pghz,
            "fps_per_gghz": fps_per_gghz,
            "mcyc": mcyc_per_frame,
            "samples": len(win),
        })
    return out


def main():
    if len(sys.argv) < 2:
        print("Usage: clock_report.py results/RUN1 [results/RUN2 ...]")
        sys.exit(1)
    print(f"{'Run':<18} {'P':>1} {'FPS':>6} {'p50':>6} {'p99':>6} {'>33':>4} | {'State':<7} {'CPU°C':>5} | {'P-MHz':>5} {'P%':>4} {'E-MHz':>5} | {'G-MHz':>5} {'G%':>4} {'G-W':>5} | {'FPS/PGHz':>8} {'Mcyc/f':>6} {'FPS/GGHz':>8}")
    print("-" * 124)
    all_rows = []
    for arg in sys.argv[1:]:
        base = re.sub(r"\.(frames|thermal|log)$", "", arg)
        rows = analyze_run(base)
        for r in rows:
            all_rows.append(r)
            print(
                f"{r['run']:<18} {r['pass']:>1} {r['fps']:>6.2f} {r['p50']:>6.2f} {r['p99']:>6.2f} {r['over33']:>4d} | "
                f"{r['state']:<7} {r['cpu_c']:>5.1f} | {r['p_mhz']:>5.0f} {r['p_act']:>4.0f} {r['e_mhz']:>5.0f} | "
                f"{r['gpu_mhz']:>5.0f} {r['gpu_act']:>4.0f} {r['gpu_w']:>5.2f} | "
                f"{r['fps_per_pghz']:>8.2f} {r['mcyc']:>6.1f} {r['fps_per_gghz']:>8.2f}"
            )


if __name__ == "__main__":
    main()
