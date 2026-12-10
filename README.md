# qnx-latency-tool

**QNX Global Hackathon 2026 — Developer Tooling & Host Tools**

A real-time latency detection tool for QNX 8.0. It measures the
round-trip latency of QNX native message passing (`MsgSend` /
`MsgReceive` / `MsgReply`) between a client and a server, with
configurable payload size, priorities and iteration counts, and
reports min / median / p95 / max latency and jitter — plus a
host-side Python analyser that turns the raw samples into a
summary report and a chart.

- **QNX version:** SDP 8.0
- **Target:** QEMU x86_64 (also builds for Raspberry Pi 5 / aarch64)
- **Toolchain:** `qcc` (`gcc_ntox86_64`) from QNX SDP 8.0
- **Category:** Developer Tooling & Host Tools
- **License:** MIT

## Why this matters

On a real-time OS, the question is never "does it run?" but "does it
run *on time, every time?*" QNX's microkernel IPC — message passing
between processes — is the foundation of automotive, robotics and
medical systems. This tool makes that latency visible and measurable:
run it at different priorities and payload sizes, and you can see
priority inversion, scheduling jitter and the cost of a message
crossing the microkernel — the numbers that decide whether a
safety-critical system meets its deadline.

It uses QNX-specific technology throughout: native message passing,
`name_attach` / `name_open` for service discovery, and QNX priority
control (`ThreadCtl` + `SCHED_FIFO`) — which is also the basis for
the "Best Use of QNX-specific Technologies" bonus prize.

## Quick start (QNX 8.0, QEMU)

See [docs/SETUP.md](docs/SETUP.md) for the full setup, including how
to get the free QNX SDP 8.0 licence (QNX Everywhere).

```sh
source $QNX_HOST/../qnxsdp-env.sh
make -f Makefile.qnx
mkifs -v qnx/buildfile qnx/latency.ifs
./examples/run-qemu.sh qnx/latency.ifs
```

On the QNX target (the image starts the server automatically):

```sh
qnx_latency_client --size 256 --iterations 5000 \
    --csv /tmp/latency.csv --json /tmp/latency.json
```

Then, on the host:

```sh
python3 host/analyze.py latency.csv --json latency.json \
    --iterations 5000 --report latency-report.md --chart latency-chart.svg
```

## Usage

```
qnx_latency --server | --client [options]

  --name NAME              Server name (default: qnx_latency)
  --size BYTES             Payload bytes per message (default 64, max 65536)
  --iterations N           Measured iterations (default 1000)
  --warmup N               Warmup iterations, not measured (default 100)
  --client-priority N      Client thread priority (-1 = unchanged)
  --server-priority N      Server thread priority (-1 = unchanged)
  --csv FILE               Write per-sample CSV (client only)
  --json FILE              Write summary JSON (client only)
  --verbose                Verbose output
```

Example — high-priority client against a priority-20 server:

```sh
qnx_latency_server --server-priority 20 &
qnx_latency_client --size 256 --iterations 5000 --client-priority 21 \
    --csv out.csv --json out.json
```

## Output

- `latency.csv` — one row per sample: `seq,rtt_ns,rtt_us`
- `latency.json` — config + summary statistics
- `host/analyze.py` — Markdown report + SVG chart + pass/fail checks
  (p95 and max latency limits, sample-count check)

## Linux-host simulation

The same code builds on a Linux host with CMake, where it runs in a
clearly-marked simulation mode (Unix-domain socket instead of QNX
message passing) so the measurement and reporting logic can be
verified without QNX:

```sh
./examples/run-host-sim.sh
```

**The simulation numbers are Linux scheduling numbers, not QNX
real-time numbers.** They prove the logic works; the real submission
numbers must come from QNX 8.0 on QEMU (see `docs/SETUP.md`).

## Project layout

```
src/            C source: common.{h,c}, server.c, client.c
host/           Python analyser (analyze.py, stdlib only)
qnx/            QNX image buildfile (mkifs, corrected for SDP 8.0)
qnx-install/    Headless SDP 8.0 install script (install-sdp.sh)
cmake/          QNX toolchain file (unverified until the SDP is installed)
tests/          Unit test for the statistics code
examples/       run-qemu.sh, run-host-sim.sh
docs/           SETUP.md — SDP download, QEMU, submission checklist

## Status (2026-12-11, Stage 2)

- myQNX licence Accepted + Deployed; QEMU 8.2.2 installed on the host.
- **Blocked:** the QNX Software Center installer must be downloaded
  with a myQNX login in the browser (direct download returns the
  login page); then `./qnx-install/install-sdp.sh` installs SDP 8.0.
- No QNX run yet: no `qcc` build, no QEMU boot, no real QNX latency
  numbers. The Linux simulation numbers are not QNX results.
```

## Hackathon

- **Event:** QNX Global Hackathon 2026 (Devpost, qnx.devpost.com)
- **Entrant:** Johnny4Taiwan (Devpost/GitHub, Hwang) — registered 2026-12-11
- **Submission deadline:** 2026-12-16 03:00 Taipei time
- **Prizes:** $50,000 total; Grand Prize $10,000; category winner $4,000;
  Best Codelab/Tutorial $3,500; Best Use of QNX-specific Technologies $3,500
