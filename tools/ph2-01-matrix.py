#!/usr/bin/env python3
"""PH2-01 synthetic callback-timing matrix (Linux/macOS; Windows: ph2-01-matrix.ps1).

Runs `Pulse Studio --benchmark` for 32/64 channels x 64..1024 samples x AI Auto Mix off/on,
on a realtime-priority thread with the OS scheduling probe, keeps every raw JSON/CSV/stdout,
and records the exact source revision and binary hash. Synthetic only: no driver, no
interface, no real plugins. Physical measurements are a separate protocol.

usage: ph2-01-matrix.py BINARY OUTDIR [--seconds 60] [--paced-seconds 30] [--quick]
"""
import argparse, hashlib, json, os, platform, subprocess, sys, time

ap = argparse.ArgumentParser()
ap.add_argument("binary"); ap.add_argument("outdir")
ap.add_argument("--seconds", type=float, default=60)
ap.add_argument("--paced-seconds", type=float, default=30)
ap.add_argument("--quick", action="store_true", help="unpaced matrix only")
a = ap.parse_args()
os.makedirs(a.outdir, exist_ok=True)
binary = os.path.abspath(a.binary)

def sh(cmd):
    try: return subprocess.run(cmd, shell=True, capture_output=True, text=True, timeout=20).stdout.strip()
    except Exception as e: return f"n/a ({e})"

src = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
meta = {
    "binary": binary,
    "binarySha256": hashlib.sha256(open(binary, "rb").read()).hexdigest(),
    "gitRevision": sh(f"git -C '{src}' rev-parse HEAD"),
    "gitStatus": sh(f"git -C '{src}' status --short"),
    "platform": platform.platform(), "machine": platform.machine(),
    "cpu": sh("grep -m1 'model name' /proc/cpuinfo") or sh("sysctl -n machdep.cpu.brand_string"),
    "logicalCpus": os.cpu_count(),
    "governor": sh("cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor"),
    "virtualisation": sh("systemd-detect-virt"),
    "started": time.strftime("%Y-%m-%dT%H:%M:%S%z"),
}
json.dump(meta, open(os.path.join(a.outdir, "environment.json"), "w"), indent=1)

results = []
def run(label, args):
    name = f"{len(results):03d}-{label}"
    wd = os.path.join(a.outdir, name); os.makedirs(wd, exist_ok=True)
    full = ["--benchmark", "--probe", "--raw=raw.csv"] + ([] if "--message-thread" in args else ["--realtime"]) + [x for x in args if x != "--message-thread"]
    env = dict(os.environ); env.setdefault("DISPLAY", ":99")
    p = subprocess.run([binary] + full, cwd=wd, env=env, capture_output=True, text=True, timeout=7200)
    open(os.path.join(wd, "stdout.txt"), "w").write(p.stdout + "\n--- stderr ---\n" + p.stderr)
    try: j = json.load(open(os.path.join(wd, "PulseStudio-benchmark.json")))
    except Exception as e: j = {"error": str(e)}
    j["label"] = label; j["args"] = full; j["dir"] = name; results.append(j)
    c = j.get("callbackPercentOfDeadline", {}); pr = j.get("schedulingProbe", {})
    print(f"{label:28s} p50 {c.get('p50',0):6.2f} p99 {c.get('p99',0):6.2f} p99.9 {c.get('p99_9',0):6.2f} "
          f"max {c.get('max',0):7.2f} over {c.get('overDeadline')} stall-overlap {pr.get('overDeadlineDuringStall')} "
          f"probe>1ms {pr.get('late1ms')} thread {j.get('callbackThread')}", flush=True)
    json.dump(results, open(os.path.join(a.outdir, "results.json"), "w"), indent=1)

# A: unpaced compute cost on the normal-priority message thread (as showpc-check.ps1 runs it).
for ch in (32, 64):
    for block in (64, 128, 256, 512, 1024):
        for ai in (False, True):
            run(f"unpaced-message-{ch}ch-{block}-{'ai' if ai else 'noai'}",
                [f"--channels={ch}", f"--block={block}", "--plugins=1", f"--seconds={a.seconds}", "--message-thread"] + (["--ai"] if ai else []))
if not a.quick:
    # B: paced like a device, realtime-priority thread (--realtime implies --paced).
    for ch in (32, 64):
        for block in (64, 128, 256, 512, 1024):
            for ai in (False, True):
                run(f"paced-realtime-{ch}ch-{block}-{'ai' if ai else 'noai'}",
                    [f"--channels={ch}", f"--block={block}", "--plugins=1", f"--seconds={a.paced_seconds}"] + (["--ai"] if ai else []))
    # C: crash-safe (sandboxed) hosting, paced realtime.
    for ai in (False, True):
        run(f"paced-realtime-sandbox-32ch-256-{'ai' if ai else 'noai'}",
            ["--channels=32", "--block=256", "--plugins=1", "--sandbox", f"--seconds={a.paced_seconds}"] + (["--ai"] if ai else []))
    # D: same paced load, message thread vs realtime thread.
    for rep in range(3):
        for mt in (True, False):
            run(f"paced-{'message' if mt else 'realtime'}-64ch-256-ai-r{rep+1}",
                ["--channels=64", "--block=256", "--plugins=1", "--ai", f"--seconds={a.paced_seconds}"] + (["--message-thread", "--paced"] if mt else []))
meta["finished"] = time.strftime("%Y-%m-%dT%H:%M:%S%z")
json.dump(meta, open(os.path.join(a.outdir, "environment.json"), "w"), indent=1)
