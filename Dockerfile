# ── Stage 1: build with Emscripten ──────────────────────────────────────────
FROM emscripten/emsdk:3.1.74 AS builder

WORKDIR /src
COPY . .

RUN cmake -B build \
      -DCMAKE_TOOLCHAIN_FILE=/emsdk/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake \
      -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build

# ── Stage 2: serve with nginx ────────────────────────────────────────────────
FROM nginx:1.27-alpine AS server

COPY --from=builder /src/build/webgl_minimal.html  /usr/share/nginx/html/index.html
COPY --from=builder /src/build/webgl_minimal.js    /usr/share/nginx/html/webgl_minimal.js
COPY --from=builder /src/build/webgl_minimal.wasm  /usr/share/nginx/html/webgl_minimal.wasm

# Required: without the correct MIME type browsers refuse to stream-compile .wasm
COPY nginx.conf /etc/nginx/conf.d/default.conf

EXPOSE 8080
