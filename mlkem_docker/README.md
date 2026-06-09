# ML-KEM Benchmarking Framework

This repository provides a reproducible ML-KEM benchmarking workflow using liboqs. It measures ML-KEM-512, ML-KEM-768, and ML-KEM-1024 for key generation, encapsulation, and decapsulation with both latency and cycle counts.

## Outputs

- `output/results.csv` raw measurements
- `output/metadata.json` benchmark metadata
- `output/summary.csv` latency statistics
- `output/summary_cycles.csv` cycle statistics
- `output/plots/` PNG plots

## Docker

Build the image:

```bash
docker build -t mlkem-benchmark .
```

Run the benchmark:

```bash
docker run --rm --cpuset-cpus="0" --security-opt seccomp=unconfined mlkem-benchmark
```

The container builds liboqs from source, compiles the benchmark, runs it, and then runs the analysis script.

## Local Build

If liboqs is already installed on your system:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/benchmark
python3 scripts/analyze.py
```

## Methodology

- Warmup: 100 iterations
- Measurement: 10 batches
- Iterations per batch: 1000
- Operations are measured independently
- CPU affinity is pinned to logical core 0 when possible
- Shared secrets are validated during decapsulation and execution aborts on mismatch

## Reproducibility Notes

The benchmark records compiler details, build type, host CPU data, liboqs version, git commit, and the Docker image tag used to build the executable.
