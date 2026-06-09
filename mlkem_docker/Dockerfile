FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
ENV MLKEM_BENCHMARK_DOCKER_IMAGE=mlkem-benchmark:latest

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    cmake \
    gcc \
    git \
  libssl-dev \
    ninja-build \
    python3 \
    python3-matplotlib \
    python3-pandas \
  && rm -rf /var/lib/apt/lists/*

WORKDIR /tmp
RUN git clone --branch 0.15.0 --depth 1 https://github.com/open-quantum-safe/liboqs.git \
  && cmake -S liboqs -B liboqs/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local -DOQS_BUILD_ONLY_LIB=ON \
  && cmake --build liboqs/build \
  && cmake --install liboqs/build \
  && rm -rf liboqs

WORKDIR /workspace
COPY . /workspace

RUN cmake -S /workspace -B /workspace/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  && cmake --build /workspace/build

CMD ["bash", "/workspace/scripts/run.sh"]
