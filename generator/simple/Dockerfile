FROM ubuntu:22.04 AS builder

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake protobuf-compiler libprotobuf-dev \
    libzmq3-dev libcppzmq-dev libopencv-dev ca-certificates git \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY . .

RUN cmake -B build -DCMAKE_BUILD_TYPE=Release . && \
    cmake --build build --target simple simple_tests -- -j$(nproc) && \
    ctest --test-dir build -R SimpleTests --output-on-failure

FROM ubuntu:22.04 AS runtime

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    libprotobuf23 libzmq5 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY --from=builder /app/build/simple /app/simple

EXPOSE 5556

ENTRYPOINT ["/app/simple"]
