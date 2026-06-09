#define _POSIX_C_SOURCE 200809L

#include "benchmark.h"

#include "affinity.h"
#include "timing.h"

#include <errno.h>
#include <oqs/oqs.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

#define OUTPUT_RESULTS_FILE "results.csv"
#define OUTPUT_METADATA_FILE "metadata.json"
#define OUTPUT_FAILURE_FILE "failures.log"

typedef enum benchmark_operation {
  BENCHMARK_OPERATION_KEYGEN = 0,
  BENCHMARK_OPERATION_ENCAPS = 1,
  BENCHMARK_OPERATION_DECAPS = 2,
} benchmark_operation_t;

static const char *const k_algorithms[] = {
  "ML-KEM-512",
  "ML-KEM-768",
  "ML-KEM-1024",
};

static const char *operation_name(benchmark_operation_t operation) {
  switch (operation) {
    case BENCHMARK_OPERATION_KEYGEN:
      return "keygen";
    case BENCHMARK_OPERATION_ENCAPS:
      return "encaps";
    case BENCHMARK_OPERATION_DECAPS:
      return "decaps";
    default:
      return "unknown";
  }
}

static void log_message(const char *level, const char *format, ...) {
  va_list args;
  va_start(args, format);
  fprintf(stdout, "[%s] ", level);
  vfprintf(stdout, format, args);
  fprintf(stdout, "\n");
  va_end(args);
}

static int ensure_directory(const char *path) {
  if (mkdir(path, 0755) == 0) {
    return 0;
  }
  if (errno == EEXIST) {
    return 0;
  }
  return -1;
}

static int open_path(FILE **file, const char *path, const char *mode) {
  *file = fopen(path, mode);
  return *file == NULL ? -1 : 0;
}

static int csv_write_header(FILE *csv) {
  return fprintf(csv, "algorithm,batch,iteration,operation,time_ns,cycles\n") < 0 ? -1 : 0;
}

static int csv_write_row(FILE *csv,
                         const char *algorithm,
                         uint32_t batch,
                         uint32_t iteration,
                         benchmark_operation_t operation,
                         uint64_t time_ns,
                         uint64_t cycles) {
  return fprintf(csv,
                 "%s,%u,%u,%s,%llu,%llu\n",
                 algorithm,
                 batch,
                 iteration,
                 operation_name(operation),
                 (unsigned long long)time_ns,
                 (unsigned long long)cycles) < 0 ? -1 : 0;
}

static int escape_json_string(FILE *file, const char *text) {
  if (fputc('"', file) == EOF) {
    return -1;
  }

  for (const unsigned char *cursor = (const unsigned char *)text; *cursor != '\0'; ++cursor) {
    switch (*cursor) {
      case '"':
      case '\\':
        if (fputc('\\', file) == EOF || fputc((int)*cursor, file) == EOF) {
          return -1;
        }
        break;
      case '\b':
        if (fputs("\\b", file) == EOF) {
          return -1;
        }
        break;
      case '\f':
        if (fputs("\\f", file) == EOF) {
          return -1;
        }
        break;
      case '\n':
        if (fputs("\\n", file) == EOF) {
          return -1;
        }
        break;
      case '\r':
        if (fputs("\\r", file) == EOF) {
          return -1;
        }
        break;
      case '\t':
        if (fputs("\\t", file) == EOF) {
          return -1;
        }
        break;
      default:
        if (*cursor < 0x20) {
          if (fprintf(file, "\\u%04x", *cursor) < 0) {
            return -1;
          }
        } else if (fputc((int)*cursor, file) == EOF) {
          return -1;
        }
        break;
    }
  }

  return fputc('"', file) == EOF ? -1 : 0;
}

static int cpu_model(char *buffer, size_t buffer_size) {
  FILE *file = fopen("/proc/cpuinfo", "r");
  if (file == NULL) {
    return -1;
  }

  char line[512];
  int status = -1;
  while (fgets(line, sizeof(line), file) != NULL) {
    if (strncmp(line, "model name", 10) == 0) {
      char *colon = strchr(line, ':');
      if (colon != NULL) {
        colon += 1;
        while (*colon == ' ' || *colon == '\t') {
          ++colon;
        }
        size_t length = strcspn(colon, "\r\n");
        if (length >= buffer_size) {
          length = buffer_size - 1;
        }
        memcpy(buffer, colon, length);
        buffer[length] = '\0';
        status = 0;
        break;
      }
    }
  }

  fclose(file);
  return status;
}

static int hostname(char *buffer, size_t buffer_size) {
  return gethostname(buffer, buffer_size) == 0 ? 0 : -1;
}

static int timestamp_iso8601(char *buffer, size_t buffer_size) {
  time_t now = time(NULL);
  struct tm tm_now;
  if (localtime_r(&now, &tm_now) == NULL) {
    return -1;
  }
  return strftime(buffer, buffer_size, "%Y-%m-%dT%H:%M:%S%z", &tm_now) == 0 ? -1 : 0;
}

static int write_metadata(const benchmark_config_t *config, const char *output_dir) {
  char path[512];
  if (snprintf(path, sizeof(path), "%s/%s", output_dir, OUTPUT_METADATA_FILE) < 0) {
    return -1;
  }

  FILE *file = NULL;
  if (open_path(&file, path, "w") != 0) {
    return -1;
  }

  char time_buffer[64];
  char hostname_buffer[256];
  char cpu_buffer[512];
  if (timestamp_iso8601(time_buffer, sizeof(time_buffer)) != 0 ||
      hostname(hostname_buffer, sizeof(hostname_buffer)) != 0 ||
      cpu_model(cpu_buffer, sizeof(cpu_buffer)) != 0) {
    fclose(file);
    return -1;
  }

  const long cores = sysconf(_SC_NPROCESSORS_ONLN);
  const char *compiler_id = BENCHMARK_COMPILER_ID;
  const char *compiler_version = BENCHMARK_COMPILER_VERSION;
  const char *compiler_flags = BENCHMARK_COMPILER_FLAGS;

  int rc = 0;
  rc |= fputs("{\n", file) == EOF ? -1 : 0;

  rc |= fputs("  \"timestamp\": ", file) == EOF ? -1 : 0;
  rc |= escape_json_string(file, time_buffer);
  rc |= fputs(",\n", file) == EOF ? -1 : 0;

  rc |= fputs("  \"hostname\": ", file) == EOF ? -1 : 0;
  rc |= escape_json_string(file, hostname_buffer);
  rc |= fputs(",\n", file) == EOF ? -1 : 0;

  rc |= fputs("  \"cpu_model\": ", file) == EOF ? -1 : 0;
  rc |= escape_json_string(file, cpu_buffer);
  rc |= fputs(",\n", file) == EOF ? -1 : 0;

  rc |= fprintf(file, "  \"core_count\": %ld,\n", cores) < 0 ? -1 : 0;
  rc |= fputs("  \"liboqs_version\": ", file) == EOF ? -1 : 0;
  rc |= escape_json_string(file, OQS_version());
  rc |= fputs(",\n", file) == EOF ? -1 : 0;

  rc |= fputs("  \"compiler\": ", file) == EOF ? -1 : 0;
  rc |= escape_json_string(file, compiler_id);
  rc |= fputs(",\n", file) == EOF ? -1 : 0;

  rc |= fputs("  \"compiler_version\": ", file) == EOF ? -1 : 0;
  rc |= escape_json_string(file, compiler_version);
  rc |= fputs(",\n", file) == EOF ? -1 : 0;

  rc |= fputs("  \"compiler_flags\": ", file) == EOF ? -1 : 0;
  rc |= escape_json_string(file, compiler_flags);
  rc |= fputs(",\n", file) == EOF ? -1 : 0;

  rc |= fputs("  \"docker_image\": ", file) == EOF ? -1 : 0;
  rc |= escape_json_string(file, BENCHMARK_DOCKER_IMAGE);
  rc |= fputs(",\n", file) == EOF ? -1 : 0;

  rc |= fprintf(file, "  \"warmup_iterations\": %u,\n", config->warmup_iterations) < 0 ? -1 : 0;
  rc |= fprintf(file, "  \"measurement_batches\": %u,\n", config->measurement_batches) < 0 ? -1 : 0;
  rc |= fprintf(file, "  \"iterations_per_batch\": %u,\n", config->iterations_per_batch) < 0 ? -1 : 0;

  rc |= fputs("  \"git_commit\": ", file) == EOF ? -1 : 0;
  rc |= escape_json_string(file, BENCHMARK_GIT_COMMIT);
  rc |= fputs(",\n", file) == EOF ? -1 : 0;

  rc |= fputs("  \"build_type\": ", file) == EOF ? -1 : 0;
  rc |= escape_json_string(file, BENCHMARK_BUILD_TYPE);
  rc |= fputs("\n}\n", file) == EOF ? -1 : 0;

  fclose(file);
  return rc == 0 ? 0 : -1;
}

static int write_failure_log(const char *output_dir, const char *message) {
  char path[512];
  if (snprintf(path, sizeof(path), "%s/%s", output_dir, OUTPUT_FAILURE_FILE) < 0) {
    return -1;
  }

  FILE *file = NULL;
  if (open_path(&file, path, "a") != 0) {
    return -1;
  }

  const time_t now = time(NULL);
  fprintf(file, "[%lld] %s\n", (long long)now, message);
  fclose(file);
  return 0;
}

static int measure_keypair(const OQS_KEM *kem, uint8_t *public_key, uint8_t *secret_key, uint64_t *time_ns, uint64_t *cycles) {
  const uint64_t start_ns = clock_now_ns();
  const uint64_t start_cycles = clock_now_cycles();
  const OQS_STATUS status = OQS_KEM_keypair(kem, public_key, secret_key);
  const uint64_t end_cycles = clock_now_cycles();
  const uint64_t end_ns = clock_now_ns();

  if (status != OQS_SUCCESS) {
    return -1;
  }

  *time_ns = end_ns - start_ns;
  *cycles = end_cycles - start_cycles;
  return 0;
}

static int measure_encaps(const OQS_KEM *kem, uint8_t *ciphertext, uint8_t *shared_secret, const uint8_t *public_key, uint64_t *time_ns, uint64_t *cycles) {
  const uint64_t start_ns = clock_now_ns();
  const uint64_t start_cycles = clock_now_cycles();
  const OQS_STATUS status = OQS_KEM_encaps(kem, ciphertext, shared_secret, public_key);
  const uint64_t end_cycles = clock_now_cycles();
  const uint64_t end_ns = clock_now_ns();

  if (status != OQS_SUCCESS) {
    return -1;
  }

  *time_ns = end_ns - start_ns;
  *cycles = end_cycles - start_cycles;
  return 0;
}

static int measure_decaps(const OQS_KEM *kem, uint8_t *shared_secret, const uint8_t *ciphertext, const uint8_t *secret_key, uint64_t *time_ns, uint64_t *cycles) {
  const uint64_t start_ns = clock_now_ns();
  const uint64_t start_cycles = clock_now_cycles();
  const OQS_STATUS status = OQS_KEM_decaps(kem, shared_secret, ciphertext, secret_key);
  const uint64_t end_cycles = clock_now_cycles();
  const uint64_t end_ns = clock_now_ns();

  if (status != OQS_SUCCESS) {
    return -1;
  }

  *time_ns = end_ns - start_ns;
  *cycles = end_cycles - start_cycles;
  return 0;
}

static int run_warmup(const OQS_KEM *kem, uint32_t warmup_iterations) {
  uint8_t *public_key = malloc(kem->length_public_key);
  uint8_t *secret_key = malloc(kem->length_secret_key);
  uint8_t *ciphertext = malloc(kem->length_ciphertext);
  uint8_t *shared_secret_enc = malloc(kem->length_shared_secret);
  uint8_t *shared_secret_dec = malloc(kem->length_shared_secret);

  if (public_key == NULL || secret_key == NULL || ciphertext == NULL || shared_secret_enc == NULL || shared_secret_dec == NULL) {
    free(public_key);
    free(secret_key);
    free(ciphertext);
    free(shared_secret_enc);
    free(shared_secret_dec);
    return -1;
  }

  for (uint32_t index = 0; index < warmup_iterations; ++index) {
    uint64_t unused_ns = 0;
    uint64_t unused_cycles = 0;
    if (measure_keypair(kem, public_key, secret_key, &unused_ns, &unused_cycles) != 0 ||
        measure_encaps(kem, ciphertext, shared_secret_enc, public_key, &unused_ns, &unused_cycles) != 0 ||
        measure_decaps(kem, shared_secret_dec, ciphertext, secret_key, &unused_ns, &unused_cycles) != 0) {
      free(public_key);
      free(secret_key);
      free(ciphertext);
      free(shared_secret_enc);
      free(shared_secret_dec);
      return -1;
    }

    if (memcmp(shared_secret_enc, shared_secret_dec, kem->length_shared_secret) != 0) {
      free(public_key);
      free(secret_key);
      free(ciphertext);
      free(shared_secret_enc);
      free(shared_secret_dec);
      return -1;
    }
  }

  free(public_key);
  free(secret_key);
  free(ciphertext);
  free(shared_secret_enc);
  free(shared_secret_dec);
  return 0;
}

static int benchmark_algorithm(FILE *csv, const benchmark_config_t *config, const char *algorithm) {
  log_message("INFO", "Benchmarking %s", algorithm);

  OQS_KEM *kem = OQS_KEM_new(algorithm);
  if (kem == NULL) {
    log_message("ERROR", "Algorithm unavailable: %s", algorithm);
    write_failure_log("output", "Algorithm unavailable");
    return -1;
  }

  uint8_t *public_key = malloc(kem->length_public_key);
  uint8_t *secret_key = malloc(kem->length_secret_key);
  uint8_t *ciphertext = malloc(kem->length_ciphertext);
  uint8_t *shared_secret_enc = malloc(kem->length_shared_secret);
  uint8_t *shared_secret_dec = malloc(kem->length_shared_secret);

  if (public_key == NULL || secret_key == NULL || ciphertext == NULL || shared_secret_enc == NULL || shared_secret_dec == NULL) {
    log_message("ERROR", "Allocation failure for %s", algorithm);
    write_failure_log("output", "Allocation failure");
    free(public_key);
    free(secret_key);
    free(ciphertext);
    free(shared_secret_enc);
    free(shared_secret_dec);
    OQS_KEM_free(kem);
    return -1;
  }

  if (run_warmup(kem, config->warmup_iterations) != 0) {
    log_message("ERROR", "Warmup failed for %s", algorithm);
    write_failure_log(config->output_dir, "Warmup failed");
    free(public_key);
    free(secret_key);
    free(ciphertext);
    free(shared_secret_enc);
    free(shared_secret_dec);
    OQS_KEM_free(kem);
    return -1;
  }

  for (uint32_t batch = 1; batch <= config->measurement_batches; ++batch) {
    log_message("INFO", "Batch %u/%u", batch, config->measurement_batches);
    for (uint32_t iteration = 1; iteration <= config->iterations_per_batch; ++iteration) {
      uint64_t time_ns = 0;
      uint64_t cycles = 0;

      if (measure_keypair(kem, public_key, secret_key, &time_ns, &cycles) != 0 ||
          csv_write_row(csv, algorithm, batch, iteration, BENCHMARK_OPERATION_KEYGEN, time_ns, cycles) != 0) {
        log_message("ERROR", "Key generation failed for %s", algorithm);
        write_failure_log(config->output_dir, "Key generation failed");
        free(public_key);
        free(secret_key);
        free(ciphertext);
        free(shared_secret_enc);
        free(shared_secret_dec);
        OQS_KEM_free(kem);
        return -1;
      }

      if (measure_encaps(kem, ciphertext, shared_secret_enc, public_key, &time_ns, &cycles) != 0 ||
          csv_write_row(csv, algorithm, batch, iteration, BENCHMARK_OPERATION_ENCAPS, time_ns, cycles) != 0) {
        log_message("ERROR", "Encapsulation failed for %s", algorithm);
        write_failure_log(config->output_dir, "Encapsulation failed");
        free(public_key);
        free(secret_key);
        free(ciphertext);
        free(shared_secret_enc);
        free(shared_secret_dec);
        OQS_KEM_free(kem);
        return -1;
      }

      if (measure_decaps(kem, shared_secret_dec, ciphertext, secret_key, &time_ns, &cycles) != 0 ||
          csv_write_row(csv, algorithm, batch, iteration, BENCHMARK_OPERATION_DECAPS, time_ns, cycles) != 0) {
        log_message("ERROR", "Decapsulation failed for %s", algorithm);
        write_failure_log(config->output_dir, "Decapsulation failed");
        free(public_key);
        free(secret_key);
        free(ciphertext);
        free(shared_secret_enc);
        free(shared_secret_dec);
        OQS_KEM_free(kem);
        return -1;
      }

      if (memcmp(shared_secret_enc, shared_secret_dec, kem->length_shared_secret) != 0) {
        log_message("ERROR", "Shared secret mismatch for %s", algorithm);
        write_failure_log(config->output_dir, "Shared secret mismatch");
        free(public_key);
        free(secret_key);
        free(ciphertext);
        free(shared_secret_enc);
        free(shared_secret_dec);
        OQS_KEM_free(kem);
        return -1;
      }
    }
  }

  free(public_key);
  free(secret_key);
  free(ciphertext);
  free(shared_secret_enc);
  free(shared_secret_dec);
  OQS_KEM_free(kem);
  return 0;
}

int benchmark_run(const benchmark_config_t *config) {
  if (config == NULL || config->output_dir == NULL) {
    return -1;
  }

  if (ensure_directory(config->output_dir) != 0) {
    log_message("ERROR", "Unable to create output directory %s", config->output_dir);
    return -1;
  }

  char results_path[512];
  if (snprintf(results_path, sizeof(results_path), "%s/%s", config->output_dir, OUTPUT_RESULTS_FILE) < 0) {
    return -1;
  }

  FILE *csv = NULL;
  if (open_path(&csv, results_path, "w") != 0) {
    log_message("ERROR", "Unable to open %s", results_path);
    return -1;
  }

  if (csv_write_header(csv) != 0) {
    fclose(csv);
    return -1;
  }

  if (write_metadata(config, config->output_dir) != 0) {
    log_message("ERROR", "Unable to write metadata");
    fclose(csv);
    return -1;
  }

  if (pin_process_to_cpu0() != 0) {
    log_message("WARNING", "Failed to pin process to CPU 0");
  }

  OQS_init();

  for (size_t index = 0; index < sizeof(k_algorithms) / sizeof(k_algorithms[0]); ++index) {
    if (benchmark_algorithm(csv, config, k_algorithms[index]) != 0) {
      fclose(csv);
      OQS_destroy();
      return -1;
    }
  }

  fflush(csv);
  fclose(csv);
  OQS_destroy();
  return 0;
}

int main(void) {
  const benchmark_config_t config = {
    .warmup_iterations = 100U,
    .measurement_batches = 10U,
    .iterations_per_batch = 1000U,
    .output_dir = "output",
  };

  log_message("INFO", "Starting ML-KEM benchmark");
  if (benchmark_run(&config) != 0) {
    log_message("ERROR", "Benchmark failed");
    return EXIT_FAILURE;
  }

  log_message("INFO", "Benchmark complete");
  return EXIT_SUCCESS;
}
