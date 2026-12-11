#!/usr/bin/env python3
"""
qnx-latency-tool — host-side analyser (Python 3, standard library only).

Reads the CSV produced by qnx_latency_client (seq,rtt_ns,rtt_us) and
the optional summary JSON, and writes:
  * a Markdown summary report (--report)
  * an SVG latency-over-time chart (--chart)
  * a JSON summary with pass/fail checks (--out-json)

Pass/fail checks (defaults, tunable with --p95-limit-us etc.):
  * p95 latency below the limit
  * max latency below the limit
  * no dropped samples (row count == expected iterations, if given)

Usage:
  python3 host/analyze.py latency.csv --json latency.json \\
      --report report.md --chart chart.svg
  python3 host/analyze.py latency.csv --iterations 5000 --p95-limit-us 500

SPDX-License-Identifier: MIT
"""
import argparse
import csv
import json
import math
import statistics
import sys
from pathlib import Path


def load_csv(path):
    samples = []
    with open(path, newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            try:
                samples.append(float(row["rtt_us"]))
            except (KeyError, ValueError):
                continue
    return samples


def percentile(sorted_samples, p):
    if not sorted_samples:
        return float("nan")
    idx = math.ceil(p / 100.0 * len(sorted_samples)) - 1
    return sorted_samples[max(0, min(idx, len(sorted_samples) - 1))]


def analyse(samples):
    s = sorted(samples)
    n = len(s)
    jitter = (
        sum(abs(samples[i] - samples[i - 1]) for i in range(1, n)) / (n - 1)
        if n > 1
        else 0.0
    )
    return {
        "n": n,
        "min_us": s[0] if n else float("nan"),
        "max_us": s[-1] if n else float("nan"),
        "mean_us": statistics.fmean(s) if n else float("nan"),
        "median_us": statistics.median(s) if n else float("nan"),
        "p95_us": percentile(s, 95),
        "p99_us": percentile(s, 99),
        "stddev_us": statistics.pstdev(s) if n > 1 else 0.0,
        "jitter_us": jitter,
    }


def svg_chart(samples, path, title="QNX message-passing RTT (us)"):
    # Down-sample to at most 500 points so the SVG stays small.
    step = max(1, len(samples) // 500)
    pts = samples[::step]
    if not pts:
        return
    w, h, pad = 720, 280, 36
    lo, hi = min(pts), max(pts)
    span = (hi - lo) or 1.0

    def x(i):
        return pad + (w - 2 * pad) * i / max(1, len(pts) - 1)

    def y(v):
        return h - pad - (h - 2 * pad) * (v - lo) / span

    poly = " ".join(f"{x(i):.1f},{y(v):.1f}" for i, v in enumerate(pts))
    svg = f"""<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">
<rect width="{w}" height="{h}" fill="white"/>
<text x="{pad}" y="20" font-family="sans-serif" font-size="14">{title}</text>
<text x="{pad}" y="{h - 8}" font-family="sans-serif" font-size="11">n={len(samples)}  min={lo:.1f} us  max={hi:.1f} us</text>
<polyline points="{poly}" fill="none" stroke="#2563eb" stroke-width="1.5"/>
</svg>
"""
    Path(path).write_text(svg, encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description="Analyse qnx-latency-tool CSV output")
    ap.add_argument("csv", help="CSV file from qnx_latency_client")
    ap.add_argument("--json", help="Summary JSON from qnx_latency_client")
    ap.add_argument("--report", default="latency-report.md")
    ap.add_argument("--chart", default="latency-chart.svg")
    ap.add_argument("--out-json", default="latency-summary.json")
    ap.add_argument("--iterations", type=int, default=0,
                    help="Expected sample count (0 = don't check)")
    ap.add_argument("--p95-limit-us", type=float, default=500.0)
    ap.add_argument("--max-limit-us", type=float, default=5000.0)
    args = ap.parse_args()

    samples = load_csv(args.csv)
    if not samples:
        print(f"analyze: no samples found in {args.csv}", file=sys.stderr)
        return 1
    st = analyse(samples)

    checks = {
        "samples_present": st["n"] > 0,
        "expected_count": (st["n"] == args.iterations) if args.iterations else None,
        "p95_below_limit": st["p95_us"] < args.p95_limit_us,
        "max_below_limit": st["max_us"] < args.max_limit_us,
    }
    passed = all(v for v in checks.values() if v is not None)
    st["checks"] = checks
    st["pass"] = passed
    st["p95_limit_us"] = args.p95_limit_us
    st["max_limit_us"] = args.max_limit_us

    client_meta = {}
    if args.json:
        try:
            client_meta = json.loads(Path(args.json).read_text())
        except (OSError, json.JSONDecodeError):
            pass

    Path(args.out_json).write_text(json.dumps(st, indent=2), encoding="utf-8")
    svg_chart(samples, args.chart)

    mode = client_meta.get("mode", "unknown")
    qnx = client_meta.get("qnx_version", "8.0")
    report = f"""# QNX Latency Report

- Mode: `{mode}` (QNX {qnx})
- Samples: {st['n']}
- Payload: {client_meta.get('payload_size_bytes', '?')} bytes
- Iterations: {client_meta.get('iterations', '?')}

## Latency (microseconds)

| metric | us |
|---|---:|
| min | {st['min_us']:.3f} |
| median | {st['median_us']:.3f} |
| mean | {st['mean_us']:.3f} |
| p95 | {st['p95_us']:.3f} |
| p99 | {st['p99_us']:.3f} |
| max | {st['max_us']:.3f} |
| stddev | {st['stddev_us']:.3f} |
| jitter (mean |Δ|) | {st['jitter_us']:.3f} |

## Checks

- p95 < {args.p95_limit_us} us: {'PASS' if checks['p95_below_limit'] else 'FAIL'}
- max < {args.max_limit_us} us: {'PASS' if checks['max_below_limit'] else 'FAIL'}
- expected count ({args.iterations}): {'PASS' if checks['expected_count'] else ('SKIP' if checks['expected_count'] is None else 'FAIL')}

**Overall: {'PASS' if passed else 'FAIL'}**

Chart: `{args.chart}` — latency over time (down-sampled to 500 points).
"""
    Path(args.report).write_text(report, encoding="utf-8")
    print(f"analyze: n={st['n']} median={st['median_us']:.3f} us "
          f"p95={st['p95_us']:.3f} us max={st['max_us']:.3f} us "
          f"-> {'PASS' if passed else 'FAIL'}")
    print(f"analyze: wrote {args.report}, {args.chart}, {args.out_json}")
    return 0 if passed else 2


if __name__ == "__main__":
    raise SystemExit(main())
