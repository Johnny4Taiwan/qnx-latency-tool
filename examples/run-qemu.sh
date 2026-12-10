#!/bin/sh
# Boot the QNX 8.0 latency image in QEMU (x86_64).
# Requires: QNX SDP 8.0 installed, qnx/latency.ifs built with mkifs,
# and qemu-system-x86_64 on the host. See docs/SETUP.md.
#   ./examples/run-qemu.sh [image]
#
# This VM has no /dev/kvm and very little free RAM, so QEMU runs with
# software emulation (TCG, multithreaded) and 256 MB of guest RAM by
# default. Override the guest RAM with QEMU_MEM, e.g. QEMU_MEM=512.
set -e
IMAGE="${1:-qnx/latency.ifs}"
MEM="${QEMU_MEM:-256}"
if [ ! -f "$IMAGE" ]; then
    echo "run-qemu: image not found: $IMAGE" >&2
    echo "Build it first: mkifs -v qnx/buildfile $IMAGE" >&2
    exit 1
fi
exec qemu-system-x86_64 -m "$MEM" -cpu max -smp 2 \
    -accel tcg,thread=multi \
    -kernel "$IMAGE" -nographic -serial mon:stdio
