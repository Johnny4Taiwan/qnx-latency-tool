#!/bin/sh
# Boot the QNX 8.0 latency image in QEMU (x86_64).
# Requires: QNX SDP 8.0 installed, qnx/latency.ifs built with mkifs,
# and qemu-system-x86_64 on the host. See docs/SETUP.md.
#   ./examples/run-qemu.sh [image]
set -e
IMAGE="${1:-qnx/latency.ifs}"
if [ ! -f "$IMAGE" ]; then
    echo "run-qemu: image not found: $IMAGE" >&2
    echo "Build it first: mkifs -v qnx/buildfile $IMAGE" >&2
    exit 1
fi
exec qemu-system-x86_64 -m 512 -kernel "$IMAGE" -nographic -serial mon:stdio
