#!/usr/bin/env bash
set -euo pipefail
mkdir -p /app/results
printf 'pattern,rate,seed,active_cycles,total_cycles,injected,delivered,rejected,stalls,avg_latency,max_latency,throughput,avg_hops,avg_queued\n' > /app/results/experiments.csv
for pattern in uniform hotspot; do
  for rate in 0.1 0.4 0.9; do
    /app/noc "$pattern" "$rate" 500 5000 407 /app/results/experiments.csv
  done
done
python3 /app/scripts/plot.py /app/results/experiments.csv /app/results
