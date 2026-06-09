#define _POSIX_C_SOURCE 200809L

#include "timing.h"

#include <stdint.h>
#include <time.h>

#if !defined(__x86_64__) && !defined(__i386__)
#error "This benchmark requires x86 support for __rdtscp()."
#endif

#include <x86intrin.h>

uint64_t clock_now_ns(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
  return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

uint64_t clock_now_cycles(void) {
  unsigned int aux = 0;
  return (uint64_t)__rdtscp(&aux);
}
