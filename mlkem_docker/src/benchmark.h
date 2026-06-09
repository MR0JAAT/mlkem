#ifndef MLKEM_BENCHMARK_BENCHMARK_H
#define MLKEM_BENCHMARK_BENCHMARK_H

#include <stdint.h>

typedef struct benchmark_config {
  uint32_t warmup_iterations;
  uint32_t measurement_batches;
  uint32_t iterations_per_batch;
  const char *output_dir;
} benchmark_config_t;

int benchmark_run(const benchmark_config_t *config);

#endif
