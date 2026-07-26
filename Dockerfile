# syntax=docker/dockerfile:1

FROM alpine:3.22 AS builder

RUN apk add --no-cache build-base cmake ninja

WORKDIR /src
COPY CMakeLists.txt ./
COPY include/ include/
COPY src/ src/

RUN cmake \
        -S . \
        -B build \
        -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DBENCHZERO_ENABLE_DOCS=OFF \
        -DBENCHZERO_ENABLE_TESTS=OFF \
        -DBENCHZERO_ENABLE_SANITIZERS=OFF \
    && cmake --build build --parallel

FROM alpine:3.22 AS runtime

RUN addgroup -S benchzero \
    && adduser -S -G benchzero -h /app benchzero

WORKDIR /app
COPY --from=builder /src/build/dut_simulator /app/dut_simulator
COPY --from=builder /src/build/benchzero_tester /app/benchzero_tester

USER benchzero
EXPOSE 9000

CMD ["./dut_simulator", "--host", "0.0.0.0", "--port", "9000", "--fault", "none"]

