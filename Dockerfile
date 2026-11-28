# syntax=docker/dockerfile:1

# ---- Stage 1: Build ----
FROM debian:bookworm-slim AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src

COPY CMakeLists.txt ./
COPY include ./include
COPY src ./src
COPY tests ./tests

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build --target ThermoSimStudio -j"$(nproc)" \
    && strip build/bin/ThermoSimStudio

# ---- Stage 2: Runtime ----
FROM debian:bookworm-slim AS runtime

RUN useradd --system --create-home --home-dir /app --shell /usr/sbin/nologin appuser \
    && mkdir -p /app/data/results \
    && chown -R appuser:appuser /app

WORKDIR /app

COPY --from=builder --chown=appuser:appuser /src/build/bin/ThermoSimStudio /app/ThermoSimStudio

ENV PORT=8780
ENV BIND_ADDRESS=0.0.0.0

EXPOSE 8780

USER appuser

CMD ["/app/ThermoSimStudio"]
