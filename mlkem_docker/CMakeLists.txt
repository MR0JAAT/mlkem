cmake_minimum_required(VERSION 3.20)

project(mlkem_benchmark VERSION 1.0.0 LANGUAGES C)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

find_path(OQS_INCLUDE_DIR NAMES oqs/oqs.h)
find_library(OQS_LIBRARY NAMES oqs liboqs)
find_package(OpenSSL REQUIRED)

if(NOT OQS_INCLUDE_DIR OR NOT OQS_LIBRARY)
  message(FATAL_ERROR "liboqs not found. Install liboqs or build inside the provided Docker image.")
endif()

find_package(PkgConfig QUIET)

execute_process(
  COMMAND git rev-parse --short HEAD
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  OUTPUT_VARIABLE GIT_COMMIT
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)

if(NOT GIT_COMMIT)
  set(GIT_COMMIT "unknown")
endif()

if(DEFINED ENV{MLKEM_BENCHMARK_DOCKER_IMAGE} AND NOT "$ENV{MLKEM_BENCHMARK_DOCKER_IMAGE}" STREQUAL "")
  set(DOCKER_IMAGE "$ENV{MLKEM_BENCHMARK_DOCKER_IMAGE}")
else()
  set(DOCKER_IMAGE "unknown")
endif()

add_executable(benchmark
  src/affinity.c
  src/benchmark.c
  src/statistics.c
  src/timing.c
)

target_include_directories(benchmark PRIVATE ${OQS_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_options(benchmark PRIVATE
  -O3
  -DNDEBUG
  -march=native
  -Wall
  -Wextra
  -Wpedantic
)

target_compile_definitions(benchmark PRIVATE
  BENCHMARK_GIT_COMMIT="${GIT_COMMIT}"
  BENCHMARK_DOCKER_IMAGE="${DOCKER_IMAGE}"
  BENCHMARK_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
  BENCHMARK_COMPILER_ID="${CMAKE_C_COMPILER_ID}"
  BENCHMARK_COMPILER_VERSION="${CMAKE_C_COMPILER_VERSION}"
  BENCHMARK_COMPILER_FLAGS="-O3 -DNDEBUG -march=native -Wall -Wextra -Wpedantic"
)

target_link_libraries(benchmark PRIVATE ${OQS_LIBRARY} OpenSSL::Crypto m)

install(TARGETS benchmark RUNTIME DESTINATION bin)
