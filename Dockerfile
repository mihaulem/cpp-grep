# ---------- build stage ----------
FROM ubuntu:24.04 AS build

ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install --no-install-recommends -y \
    ca-certificates \
    cmake \
    g++-14 \
    gcc-14 \
    git \
    ninja-build \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY . .

RUN cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_EXPORT_COMPILE_COMMANDS=OFF -DCMAKE_C_COMPILER=gcc-14 -DCMAKE_CXX_COMPILER=g++-14 \
 && cmake --build build-ninja -j$(nproc)

# ---------- runtime stage ----------
FROM ubuntu:24.04

WORKDIR /app

COPY --from=build /app/build-ninja/cpp-grep /usr/local/bin/cpp-grep

ENTRYPOINT ["cpp-grep"]
