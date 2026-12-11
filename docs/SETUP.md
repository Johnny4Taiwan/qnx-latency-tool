# Setup — QNX SDP 8.0, QEMU, and the latency tool

## Status (2026-12-11, Stage 1)

| Item | Status |
|---|---|
| QNX SDP 8.0 download | **BLOCKED — needs a myQNX account.** See below. No QNX image was booted in Stage 1. |
| QEMU on this VM | **Not installed.** `qemu-system-x86_64` is not present; `sudo apt install qemu-system-x86` was not run in Stage 1 (VM had only ~360 MB free RAM at the time). Install it on the build host before running `examples/run-qemu.sh`. |
| QNX-target build (qcc) | **Not verified.** The QNX code paths in `src/` use real QNX APIs (`name_attach`, `MsgSend`, `MsgReceive`, `MsgReply`, `ChannelCreate` via `name_attach`, `ThreadCtl`), but they have not been compiled with `qcc` yet because the SDP is not installed. |
| Linux-host simulation | **Verified.** The same measurement logic, CSV/JSON output and host analyser run end to end on Linux (see `examples/run-host-sim.sh`). This is a simulation, not a QNX run. |

## 1. Getting QNX SDP 8.0 (QNX Everywhere) — Hwang must do this

QNX SDP 8.0 is free for non-commercial use, but it is **not** a direct
download. The steps, confirmed on 2026-12-11 at
https://qnx.software/en/developers/get-started/qnx-everywhere, are:

1. Create a free **myQNX account** at https://qnx.software
   (the page says: "To receive your license, you must have a myQNX account").
2. Log in, then complete the **QNX Everywhere license form**.
3. After the request is processed, you receive the QNX software
   license for non-commercial use.
4. Download and install **QNX SDP 8.0 via the QNX Software Center**.

No account was created in Hwang's name during Stage 1 — that step
requires his own email and agreement to BlackBerry's terms, so it is
left for him (or a later browser task with his login).

## 2. Building for QNX 8.0 (once the SDP is installed)

```sh
# Inside the SDP environment (Linux host):
source $QNX_HOST/../qnxsdp-env.sh

# Option A — QNX Makefile (x86_64, QEMU target):
make -f Makefile.qnx

# Option B — CMake with the QNX toolchain:
cmake -B build-qnx -DCMAKE_TOOLCHAIN_FILE=cmake/qnx-toolchain.cmake \
      -DQNX_TARGET_TRIPLET=x86_64-pc-nto-qnx8.0.0
cmake --build build-qnx
```

Target: **QEMU x86_64**, QNX version **8.0**, toolchain **qcc
(`gcc_ntox86_64`)**. For a Raspberry Pi 5, use `TARGET=aarch64le`
with the corresponding triplet.

## 3. Building the QEMU image and booting it

```sh
mkifs -v qnx/buildfile qnx/latency.ifs
./examples/run-qemu.sh qnx/latency.ifs
```

On the QNX target:

```sh
# The image starts the server automatically at priority 20.
qnx_latency_client --size 256 --iterations 5000 \
    --csv /tmp/latency.csv --json /tmp/latency.json
```

Copy `/tmp/latency.csv` / `/tmp/latency.json` back to the host and run:

```sh
python3 host/analyze.py latency.csv --json latency.json \
    --iterations 5000 --report latency-report.md --chart latency-chart.svg
```

## 4. Linux-host simulation (verification only)

```sh
./examples/run-host-sim.sh
```

This builds with host gcc, runs the server and client over a Unix-domain
socket, and produces `examples/latency-report.md`. The numbers are
Linux scheduling numbers, not QNX real-time numbers — they only prove
the measurement, statistics and reporting code works.

## 5. What the tool measures

- Round-trip time of a QNX native message (`MsgSend` → server
  `MsgReceive` → `MsgReply`), with configurable payload size,
  iteration count, warmup, and client/server priorities.
- Reports min / median / mean / p95 / p99 / max / stddev / jitter
  (mean absolute successive difference), in microseconds.
- Output: per-sample CSV (`seq,rtt_ns,rtt_us`) and a summary JSON,
  consumed by `host/analyze.py` for a Markdown report and an SVG chart.

## 6. Hackathon submission checklist (Devpost)

- [ ] QNX SDP 8.0 installed, `qcc` build succeeds for x86_64
- [ ] Image boots in QEMU, server + client run on QNX 8.0
- [ ] Real QNX latency CSV/JSON captured (not the Linux simulation)
- [ ] Demo video < 3 min on YouTube, showing the tool running on QNX
- [ ] Public GitHub repo with MIT LICENSE, README, build/run instructions
- [ ] Devpost submission: category **Developer Tooling & Host Tools**,
      repo URL, video URL, description, evidence of QNX use
- [ ] Codelab/tutorial URL (for the Best Codelab/Tutorial bonus, $3,500)
- [ ] Submit before **2026-12-16 03:00 Taipei time**
