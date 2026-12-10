# Setup — QNX SDP 8.0, QEMU, and the latency tool

## Status (2026-12-11, Stage 2)

| Item | Status |
|---|---|
| myQNX account + licence | **DONE.** Existing account hcl1023@yahoo.com.tw (Johnny HW). QNX SDP 8.0 Perpetual Developer License, Non-Commercial Single-User, serial 911285-10514925, Accepted and Deployed 2026-12-11 03:12 Taipei. |
| QNX Software Center download | **BLOCKED — needs a myQNX login in the browser.** A direct `curl` of https://www.qnx.com/download/download/79441/qnx-setup-2.0.4-202501021438-linux.run returns the myQNX login page (28 KB HTML), not the 99.85 MB installer. There is no public, login-free download. A browser task with the saved myQNX login must download it into `qnx-install/`. See §1. |
| QNX SDP 8.0 install | **NOT DONE.** Blocked on the download above, plus the Software Center CLI needs the myQNX password on its command line (`qnxsoftwarecenter_clt -myqnx.user … -myqnx.password …`); no credential value is stored in this repo. Script ready: `qnx-install/install-sdp.sh`. |
| QEMU on this VM | **INSTALLED.** qemu-system-x86 1:8.2.2+ds-0ubuntu1.20 (`qemu-system-x86_64`, verified `--version`). No `/dev/kvm`, so QEMU runs under TCG (software emulation); guest RAM defaults to 256 MB in `examples/run-qemu.sh` because the VM has only ~430 MB available. |
| QNX-target build (qcc) | **NOT VERIFIED.** No `qcc` yet (SDP not installed). The QNX code paths in `src/` use real QNX APIs (`name_attach`, `MsgSend`, `MsgReceive`, `MsgReply`, `ChannelCreate` via `name_attach`, `ThreadCtl`). |
| Buildfile | **CORRECTED for SDP 8.0, still unverified with real mkifs.** Stage 1 used 7.x-era values that do not work on 8.0 (see §2). Fixed against the official 8.0 docs; must be verified with `dumpifs` after the first build. |
| Linux-host simulation | **Verified.** The same measurement logic, CSV/JSON output and host analyser run end to end on Linux (see `examples/run-host-sim.sh`). This is a simulation, not a QNX run. |

## 1. Getting QNX SDP 8.0 (QNX Everywhere) — done except the download

QNX SDP 8.0 is free for non-commercial use, but it is **not** a direct
download. The steps, confirmed on 2026-12-11 at
https://qnx.software/en/developers/get-started/qnx-everywhere, are:

1. Create a free **myQNX account** at https://qnx.software
   (the page says: "To receive your license, you must have a myQNX account").
2. Log in, then complete the **QNX Everywhere license form**.
3. After the request is processed, you receive the QNX software
   license for non-commercial use.
4. Download and install **QNX SDP 8.0 via the QNX Software Center**.

Steps 1–3 are done (account hcl1023@yahoo.com.tw, licence Accepted +
Deployed). Step 4 is blocked as follows:

- **Download:** the installer link
  https://www.qnx.com/download/download/79441/qnx-setup-2.0.4-202501021438-linux.run
  (QNX Software Center 2.0.4, Linux Hosts, 99.85 MB) redirects to
  `support7.qnx.com`, then to the myQNX login page
  `https://www.qnx.com/account/authenticate.html`. `curl` without a
  login gets an HTML login page. **A browser task using the saved
  myQNX login must download the file into `qnx-install/`** (the
  earlier placeholder file that contained the login page was deleted).
- **Install:** run `./qnx-install/install-sdp.sh` (headless, see the
  script header). It installs the Software Center into `~/qnx`, then
  runs `qnxsoftwarecenter_clt` with `-activateAll`, `-mirrorBaseline
  qnx800`, `-installBaseline com.qnx.qnx800 -destination ~/qnx800`
  (about 6.4 GB installed; the 47 GB Quick Start QEMU image is
  deliberately NOT installed — this project boots its own small
  mkifs image). The CLI needs `QNX_USER` / `QNX_PASSWORD` as
  environment variables; the password is prompted for if unset and
  is never stored in the repo.

## 2. Buildfile corrections for SDP 8.0 (Stage 2)

The Stage 1 `qnx/buildfile` was written from QNX 7.x patterns and
would not have booted on 8.0. It was corrected on 2026-12-11 against
the official SDP 8.0 docs ("Minimal configuration" and "Sample
buildfile"):

| Stage 1 (wrong on 8.0) | Stage 2 (correct for 8.0) |
|---|---|
| `startup-bios` | `startup-x86 -v` |
| `procmgr_symlink ../../proc/boot/libc.so.4 /usr/lib/ldqnx.so.2` | `/usr/lib/ldqnx-64.so.2=ldqnx-64.so.2` (the 64-bit runtime linker is a separate file; libc is now `libc.so.6`) |
| `/lib/dll/libc.so.4`, `/lib/dll/libm.so.3` | `libc.so`, `libm.so` (unversioned, resolved via `$QNX_TARGET`) |
| no `libgcc_s.so.1` | `libgcc_s.so.1` (required in 8.0 images) |
| `reopen /dev/con1`, no serial driver | `devc-ser8250 -e -b115200 &`, `waitfor /dev/ser1`, `reopen /dev/ser1` |
| `on -p 20 /bin/qnx_latency_server … &` | `/bin/qnx_latency_server --server-priority 20 &` (`on` is not in the image; the server sets its own priority via `ThreadCtl`) |
| no `/tmp` | `[type=link] /tmp=/dev/shmem` (the client writes CSV/JSON to `/tmp`) |
| binaries as bare `/bin/qnx_latency_server` | `[perms=0755] /bin/qnx_latency_server=qnx_latency_server` (explicit host source, run mkifs from the repo root) |
| `[image=0x100000]` | `[image=0x1400000]` (matches the 8.0 minimal config) |

`[virtual=x86_64,bios +compress]` was kept — it is still valid in the
8.0 minimal config. The buildfile is **still unverified with real
mkifs**; verify with `dumpifs` after the first build.

## 3. Building for QNX 8.0 (once the SDP is installed)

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

## 4. Building the QEMU image and booting it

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

## 5. Linux-host simulation (verification only)

```sh
./examples/run-host-sim.sh
```

This builds with host gcc, runs the server and client over a Unix-domain
socket, and produces `examples/latency-report.md`. The numbers are
Linux scheduling numbers, not QNX real-time numbers — they only prove
the measurement, statistics and reporting code works.

## 6. What the tool measures

- Round-trip time of a QNX native message (`MsgSend` → server
  `MsgReceive` → `MsgReply`), with configurable payload size,
  iteration count, warmup, and client/server priorities.
- Reports min / median / mean / p95 / p99 / max / stddev / jitter
  (mean absolute successive difference), in microseconds.
- Output: per-sample CSV (`seq,rtt_ns,rtt_us`) and a summary JSON,
  consumed by `host/analyze.py` for a Markdown report and an SVG chart.

## 7. Hackathon submission checklist (Devpost)

- [x] myQNX licence Accepted + Deployed (2026-12-11)
- [x] QEMU installed on the build host (8.2.2)
- [ ] QNX Software Center downloaded (browser task, myQNX login) and SDP 8.0 installed, `qcc` build succeeds for x86_64
- [ ] Image boots in QEMU, server + client run on QNX 8.0
- [ ] Real QNX latency CSV/JSON captured (not the Linux simulation)
- [ ] Demo video < 3 min on YouTube, showing the tool running on QNX
- [ ] Public GitHub repo with MIT LICENSE, README, build/run instructions
- [ ] Devpost submission: category **Developer Tooling & Host Tools**,
      repo URL, video URL, description, evidence of QNX use
- [ ] Codelab/tutorial URL (for the Best Codelab/Tutorial bonus, $3,500)
- [ ] Submit before **2026-12-16 03:00 Taipei time**
