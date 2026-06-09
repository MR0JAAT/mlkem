#define _GNU_SOURCE

#include "affinity.h"

#include <sched.h>

int pin_process_to_cpu0(void) {
  cpu_set_t set;
  CPU_ZERO(&set);
  CPU_SET(0, &set);
  return sched_setaffinity(0, sizeof(set), &set);
}
