# Requires Emscripten SDK to be activated in the current shell:
#   emsdk activate latest  (or emsdk_env.bat)

$buildDir = "build"

if (-not (Test-Path $buildDir)) {
    New-Item -ItemType Directory -Path $buildDir | Out-Null
}

Set-Location $buildDir

emcmake cmake .. -G "Ninja" -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { Write-Error "cmake failed"; exit 1 }

cmake --build .
if ($LASTEXITCODE -ne 0) { Write-Error "build failed"; exit 1 }

Set-Location ..
Write-Host ""
Write-Host "Build OK. Run a local server in ./build/ and open webgl_minimal.html"
Write-Host "  npx serve build"
