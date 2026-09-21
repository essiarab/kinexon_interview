# syntax=docker/dockerfile:1
# Multi-stage lightweight build using Alpine Linux (~20MB final image vs ~200MB Ubuntu)
FROM alpine:3.20 AS builder

# 1. Install minimal C++20 build toolchain and libraries (< 5 seconds via apk)
RUN apk add --no-cache \
    build-base \
    cmake \
    ninja \
    protobuf-dev \
    zeromq-dev \
    git \
    ca-certificates

WORKDIR /app

# 2. Copy source tree (excluding build/, docs/, viewer/ via .dockerignore)
COPY . .

# 3. Configure and compile with Ninja and BUILD_VIEWER=OFF (skips OpenCV entirely)
RUN cmake -B build -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_CXX_STANDARD=20 \
        -DBUILD_VIEWER=OFF . && \
    cmake --build build --target simple simple_tests && \
    ctest --test-dir build -R SimpleTests --output-on-failure

# 4. Minimal runtime image (only runtime shared libraries, no compiler or dev headers)
FROM alpine:3.20 AS runtime

RUN apk add --no-cache \
    libstdc++ \
    protobuf \
    zeromq

# Unprivileged runtime user (the generator needs no root access; port 5556 is unprivileged)
RUN addgroup -S kinexon && adduser -S -G kinexon -H -s /sbin/nologin kinexon

WORKDIR /app
COPY --from=builder /app/build/simple /app/simple
USER kinexon

# Telemetry streaming port
EXPOSE 5556

ENTRYPOINT ["/app/simple"]
