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
├── CMakePresets.json   — Emscripten preset for CLion
├── Dockerfile          — multi-stage: emsdk (build) → nginx (serve)
├── Dockerfile.dev      — dev image for CLion Docker toolchain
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

**1. Run once to build the dev image:**

```powershell
.\setup-dev.ps1
```

The script builds the `webgl-dev` image and prints the exact CLion settings to configure.

**2. Follow the printed instructions:**

| Setting | Value |
|---|---|
| Toolchains → Docker → Image | `webgl-dev` |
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
