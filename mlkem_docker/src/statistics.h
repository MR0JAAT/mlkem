#ifndef MLKEM_BENCHMARK_STATISTICS_H
#define MLKEM_BENCHMARK_STATISTICS_H

#include <stddef.h>
#include <stdint.h>

typedef struct benchmark_statistics {
  double mean;
  double median;
  double minimum;
  double maximum;
  double standard_deviation;
  double variance;
  double p95;
  double p99;
} benchmark_statistics_t;

int statistics_compute_u64(const uint64_t *values, size_t count, benchmark_statistics_t *out);

#endif
