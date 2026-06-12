# WebGL Minimal

A minimal WebGL2 example written in C++ and compiled to WebAssembly via Emscripten.
Renders a single color-interpolated triangle in the browser.

## Stack

- **C++17** — application logic and WebGL calls via the Emscripten API
- **Emscripten** — C++ → WebAssembly + JS compiler
- **CMake + Ninja** — build system
- **nginx** — serves the compiled output

## Project structure

```
web_gl/
├── src/main.cpp        — entry point: WebGL2 init, shaders, render loop
├── shell.html          — HTML wrapper with <canvas>
├── CMakeLists.txt      — build configuration
├── Dockerfile          — multi-stage: emsdk (build) → nginx (serve)
├── compose.yml         — Docker Compose
├── nginx.conf          — nginx config with correct MIME type for .wasm
├── setup-dev.ps1       — prepares the CLion dev environment (run once)
└── build.ps1           — local build script (requires Emscripten on the host)
```

---

## Option 1 — Docker (recommended)

Only **Docker Desktop** is required. No need to install Emscripten locally.

```powershell
docker compose up --build
```

Open [http://localhost:8080](http://localhost:8080).

Subsequent runs without rebuilding:

```powershell
docker compose up
```

Stop:

```powershell
docker compose down
```

---

## Option 2 — CLion + Docker

Only **Docker Desktop** and **CLion** are required.

**1. Run once to pull the image and print setup instructions:**

```powershell
.\setup-dev.ps1
```

**2. Follow the printed instructions:**

| Setting | Value |
|---|---|
| Toolchains → Docker → Image | printed by `setup-dev.ps1` |
| CMake → Toolchain | `Docker` |
| CMake → Generator | `Unix Makefiles` |
| CMake → CMake options | `-DCMAKE_TOOLCHAIN_FILE=/emsdk/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=ON` |

**3.** `File → Reload CMake Project` — CLion indexes Emscripten headers from inside the container. No red underlines.

---

## Option 3 — Local build

### Prerequisites

| Tool | Install |
|---|---|
| [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) | see below |
| CMake ≥ 3.20 | `winget install Kitware.CMake` |
| Ninja | `winget install Ninja-build.Ninja` |
| Node.js (for dev server) | `winget install OpenJS.NodeJS` |

**Installing Emscripten:**

```powershell
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
.\emsdk install latest
.\emsdk activate latest
.\emsdk_env.ps1      # activate in the current shell session
```

### Build

```powershell
.\build.ps1
```

Output files will appear in `build/`: `webgl_minimal.html`, `.js`, `.wasm`.

### Run

WebGL requires HTTP — opening `index.html` via `file://` will not work.

```powershell
npx serve build
# open http://localhost:3000/webgl_minimal.html
```

---

## How the code works

`src/main.cpp` does three things:

1. **Creates a WebGL2 context** via `emscripten_webgl_create_context` targeting the `#canvas` element
2. **Uploads geometry** — three vertices with position (XY) and color (RGB) into a VBO/VAO
3. **Starts the render loop** via `emscripten_set_main_loop`, which calls `glDrawArrays` every frame

Shaders are written in GLSL ES 3.00 (`#version 300 es`), the standard for WebGL2.

---

## How the infrastructure works

### Compilation pipeline

A regular C++ compiler (gcc, clang) produces a native binary for a specific OS. Emscripten is the same clang but with a different backend: instead of machine code it emits **WebAssembly** (`.wasm`) — a binary format browsers execute at near-native speed.

```
main.cpp  →  emcc (Emscripten)  →  webgl_minimal.wasm
                                →  webgl_minimal.js    (JS loader)
                                →  webgl_minimal.html  (via shell.html template)
```

The JS loader initializes the `.wasm` module, allocates memory, and bridges it to browser APIs (WebGL, input events, etc.).

### CMakeLists.txt

CMake is used as the build system driver. When the Emscripten toolchain file is active (`CMAKE_TOOLCHAIN_FILE`), CMake replaces the compiler with `emcc` and the linker with `emcc` as well. The link flags in `CMakeLists.txt` (`-sUSE_WEBGL2=1`, `--shell-file`) are passed directly to `emcc` and control what the output HTML includes.

### Dockerfile — multi-stage build

```
Stage 1 (builder):  emscripten/emsdk  →  compiles .wasm + .js + .html
Stage 2 (server):   nginx:alpine      →  copies artifacts, serves over HTTP
```

The final image contains only nginx and the build artifacts (~25 MB). The full Emscripten SDK (~3 GB) stays in the intermediate layer and never makes it into the production image.

### Why file:// does not work

Browsers block `.wasm` loading from the local filesystem for security reasons (CORS policy). The file must be served over HTTP with the `Content-Type: application/wasm` header — that is what nginx does, configured in `nginx.conf`. Without the correct MIME type, browsers refuse to stream-compile the module.

### shell.html

Emscripten replaces the `{{{ SCRIPT }}}` placeholder with the generated JS loader at build time. The `Module` object must be declared **before** that placeholder — otherwise the `onRuntimeInitialized` callback is registered too late and never fires.

### CLion + Docker Toolchain

CLion runs cmake **inside the container**, but the project is bind-mounted as a volume so files physically live on the host. On first connection CLion copies the container sysroot (Emscripten headers) into a local cache. After that the container is only needed for building — code indexing and navigation use the local cache and the `compile_commands.json` generated by cmake.

```
build:  host → [docker run] → cmake inside container → compile_commands.json written to host → [container stops]
index:  CLion reads compile_commands.json + local sysroot cache (no container needed)
```

If the image version changes, reconnect the Toolchain so CLion refreshes its local header cache.
