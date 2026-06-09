#include "statistics.h"

#include <math.h>
#include <stdlib.h>

static int compare_u64(const void *lhs, const void *rhs) {
  const uint64_t left = *(const uint64_t *)lhs;
  const uint64_t right = *(const uint64_t *)rhs;
  if (left < right) {
    return -1;
  }
  if (left > right) {
    return 1;
  }
  return 0;
}

static double percentile_sorted_u64(const uint64_t *values, size_t count, double percentile) {
  if (count == 0) {
    return 0.0;
  }

  const double position = (percentile / 100.0) * (double)(count - 1);
  const size_t lower_index = (size_t)position;
  const size_t upper_index = lower_index + 1 < count ? lower_index + 1 : lower_index;
  const double fraction = position - (double)lower_index;

  return (double)values[lower_index] + ((double)values[upper_index] - (double)values[lower_index]) * fraction;
}

int statistics_compute_u64(const uint64_t *values, size_t count, benchmark_statistics_t *out) {
  if (values == NULL || out == NULL || count == 0) {
    return -1;
  }

  uint64_t *sorted = malloc(count * sizeof(*sorted));
  if (sorted == NULL) {
    return -1;
  }

  for (size_t index = 0; index < count; ++index) {
    sorted[index] = values[index];
  }

  qsort(sorted, count, sizeof(*sorted), compare_u64);

  long double sum = 0.0L;
  long double sum_squares = 0.0L;
  for (size_t index = 0; index < count; ++index) {
    const long double value = (long double)values[index];
    sum += value;
    sum_squares += value * value;
  }

  const long double mean = sum / (long double)count;
  long double variance = 0.0L;
  if (count > 1) {
    variance = (sum_squares - ((sum * sum) / (long double)count)) / (long double)(count - 1);
  }
  if (variance < 0.0L) {
    variance = 0.0L;
  }

  out->mean = (double)mean;
  out->median = (count % 2 == 0)
    ? ((double)sorted[count / 2 - 1] + (double)sorted[count / 2]) / 2.0
    : (double)sorted[count / 2];
  out->minimum = (double)sorted[0];
  out->maximum = (double)sorted[count - 1];
  out->variance = (double)variance;
  out->standard_deviation = (double)sqrt((double)variance);
  out->p95 = percentile_sorted_u64(sorted, count, 95.0);
  out->p99 = percentile_sorted_u64(sorted, count, 99.0);

  free(sorted);
  return 0;
}
