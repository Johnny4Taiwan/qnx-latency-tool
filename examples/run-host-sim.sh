#!/bin/sh
# Run the Linux-host simulation end to end (NOT a QNX run).
# Builds with CMake, starts the server, runs the client, analyses the
# results. Used to verify the measurement and reporting logic.
set -e
cd "$(dirname "$0")/.."
cmake -S . -B build-host -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build-host -j
./build-host/qnx_latency_server &
SERVER_PID=$!
trap 'kill $SERVER_PID 2>/dev/null || true' EXIT
sleep 1
./build-host/qnx_latency_client --size 256 --iterations 1000 --warmup 100 \
    --csv examples/latency.csv --json examples/latency.json
python3 host/analyze.py examples/latency.csv --json examples/latency.json \
    --iterations 1000 --report examples/latency-report.md \
    --chart examples/latency-chart.svg --out-json examples/latency-summary.json
echo "--- report ---"
cat examples/latency-report.md
