# ML-KEM Performance Benchmarking Framework

## Scope

This repository benchmarks ML-KEM-512, ML-KEM-768, and ML-KEM-1024 using liboqs.

## Requirements

- Measure key generation, encapsulation, and decapsulation independently.
- Use `clock_gettime(CLOCK_MONOTONIC_RAW)` for timing in nanoseconds.
- Use `__rdtscp()` for cycle counts.
- Pin the benchmark process to CPU 0 with `sched_setaffinity()`.
- Store raw measurements as CSV with columns `algorithm,batch,iteration,operation,time_ns,cycles`.
- Validate shared secrets and abort on mismatch.
- Generate metadata and summary output suitable for reproducible research.
- Run inside Docker on Ubuntu 24.04.

## Project Layout

- `src/` contains the C benchmark implementation.
- `scripts/analyze.py` computes summaries and plots.
- `scripts/run.sh` builds, runs, and analyzes.
- `output/` stores generated artifacts.
- `tests/` holds future validation tests.

## Execution Model

- Warmup: 100 iterations.
- Measurement: 10 batches of 1000 iterations per operation.
- Total measured executions: 10000 per operation and algorithm.
