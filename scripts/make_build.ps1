# make_build.ps1
# Configure and build the kvstore CMake project.
# Run from any directory; the project root is derived from this script's location.

$ErrorActionPreference = "Stop"

# Resolve project root (parent directory of scripts).
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $ProjectRoot "build"

Write-Host ""
Write-Host "========================================"   -ForegroundColor Cyan
Write-Host "       KVStore CMake Build"                 -ForegroundColor Cyan
Write-Host "========================================"   -ForegroundColor Cyan
Write-Host "Project root: $ProjectRoot"
Write-Host "Build directory: $BuildDir"
Write-Host ""

# Step 0: Clean the build directory.
& "$PSScriptRoot\make_clean.ps1"

# Step 1: Verify prerequisites.
Write-Host "[1/3] Checking prerequisites..." -ForegroundColor Yellow

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    Write-Error "CMake was not found. Add CMake to your PATH or open a Visual Studio Developer PowerShell."
    exit 1
}

if (-not (Test-Path (Join-Path $ProjectRoot "CMakeLists.txt"))) {
    Write-Error "CMakeLists.txt was not found in $ProjectRoot"
    exit 1
}

Write-Host "CMake found: $((Get-Command cmake).Source)" -ForegroundColor Green
Write-Host "CMakeLists.txt found." -ForegroundColor Green

# Step 2: Configure the project.
Write-Host ""
Write-Host "[2/3] Configuring CMake and resolving dependencies..." -ForegroundColor Yellow

Push-Location $ProjectRoot
try {
    cmake -S $ProjectRoot -B (Join-Path $ProjectRoot "build") `
        "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"

    if ($LASTEXITCODE -ne 0) {
        Write-Error "CMake configuration failed with exit code $LASTEXITCODE"
        exit 1
    }

    Write-Host "Configuration completed successfully." -ForegroundColor Green

    # Step 3: Compile the project.
    Write-Host ""
    Write-Host "[3/3] Building KVStore..." -ForegroundColor Yellow

    cmake --build build
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Build failed with exit code $LASTEXITCODE"
        exit 1
    }

    Write-Host ""
    Write-Host "========================================"   -ForegroundColor Green
    Write-Host "       BUILD SUCCEEDED"                     -ForegroundColor Green
    Write-Host "========================================"   -ForegroundColor Green
}
finally {
    Pop-Location
}
