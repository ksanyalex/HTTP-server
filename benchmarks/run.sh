#!/usr/bin/env bash

set -euo pipefail

cd "$(dirname "$0")/.."

scenario="$1"
connections="$2"
threads="${3:-8}"

case "$scenario" in
    health)
        script="report.lua"
        path="/health"
        seed=0
        ;;
    read-heavy)
        script="read_heavy.lua"
        path="/"
        seed=100
        ;;
    write-heavy)
        script="write_heavy.lua"
        path="/"
        seed=100
        ;;
    hot-key)
        script="hot_key.lua"
        path="/items/1/increment"
        seed=1
        ;;
    mixed)
        script="mixed.lua"
        path="/"
        seed=100
        ;;
    *)
        echo "Unknown scenario: $scenario"
        exit 1
        ;;
esac

mkdir -p benchmarks/results

output="benchmarks/results/${scenario}-t${threads}-c${connections}.txt"

/tmp/http-server-perf/server --port 18081 --threads "$threads" \
    > /tmp/http-benchmark-server.log 2>&1 &

pid=$!

trap 'kill -TERM "$pid" 2>/dev/null || true; wait "$pid" || true' EXIT

sleep 1

curl -fsS --max-time 5 http://127.0.0.1:18081/health
echo

if [ "$seed" -gt 0 ]; then
    python3 benchmarks/seed.py "$seed"
fi

wrk -t4 -c"$connections" -d60s --timeout 5s --latency \
    -s "benchmarks/$script" \
    "http://127.0.0.1:18081$path" \
    | tee "$output"

grep -E 'VmRSS|VmHWM' /proc/"$pid"/status \
    | tee -a "$output"

if [ "$scenario" = "hot-key" ]; then
    echo "Final item:" | tee -a "$output"

    curl -fsS --max-time 15 \
        http://127.0.0.1:18081/items/1 \
        | tee -a "$output"

    echo
fi