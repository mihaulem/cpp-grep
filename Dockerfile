# ---------- build stage ----------
FROM ubuntu:22.04 AS build

RUN apt-get update && apt-get install --no-install-recommends -y \
    ca-certificates \
    build-essential \
    cmake \
    git \
    ninja-build \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY . .

RUN cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_EXPORT_COMPILE_COMMANDS=OFF \
 && cmake --build build-ninja -j$(nproc)

# ---------- runtime stage ----------
FROM ubuntu:22.04

WORKDIR /app

COPY --from=build /app/build-ninja/cpp-grep /usr/local/bin/cpp-grep

ENTRYPOINT ["cpp-grep"]
