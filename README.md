# 2x2 SystemC NoC Simulator

A clocked packet-level, store-and-forward 2x2 mesh network-on-chip model with XY routing, four-packet input FIFOs, round-robin output arbitration, and backpressure.

## Run

Build and execute from the repository root (Docker Desktop in Linux container mode):

```sh
docker build -t noc-project .
docker run --rm -v "${PWD}/results:/app/results" noc-project
```

The bind-mount syntax above works in PowerShell and typical Unix shells. On Windows, use PowerShell rather than CMD.

The container produces `results/experiments.csv`, `results/latency.png`, `results/throughput.png`, and `results/rejections.png`.

## Model assumptions

- 2x2 mesh; node IDs: 0 top-left, 1 top-right, 2 bottom-left, 3 bottom-right.
- 10 ns clock period; one packet hop per cycle at most.
- One packet per output per router per cycle, depth-four per-input FIFOs.
- Transfer admission uses beginning-of-cycle occupancy (conservative backpressure).
- Uniform traffic selects a destination uniformly from the other three nodes.
- Hotspot traffic sends nodes 0-2 to node 3; node 3 chooses a different random destination.
- Packet injection is Bernoulli per node per cycle. Rejected injection attempts are counted and not retried.
- Each experiment injects for 500 cycles, then drains until empty or 5000 additional cycles.
- All accepted packets must arrive once with unchanged metadata/payload, or simulation fails.
- Packet-level model; no flits, virtual channels, physical power, or transistor-level timing.

## Experiment metrics

- `avg_latency`: cycles from successful injection through local delivery, inclusive.
- `throughput`: delivered packets / total cycles, including drain.
- `rejected`: attempted injections refused because a local FIFO was full.
- `stalls`: output transfer attempts blocked by full downstream input FIFOs.

The simulator uses a fixed random seed (407) for reproducibility. Actual results must be measured by running the container; no expected numeric results are assumed.
