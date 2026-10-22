# make_clean.ps1
# Clean the kvstore CMake project.
# Run from any directory; the project root is derived from this script's location.

$ErrorActionPreference = "Stop"

# Resolve project root (parent directory of scripts).
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $ProjectRoot "build"
$OutputDir = Join-Path $ProjectRoot "out"

# Remove build and output directories if they exist.
Write-Host "[1/1] Removing build and output directories..." -ForegroundColor Yellow

Write-Host "Build directory: $BuildDir"
Remove-Item -Recurse -Force $BuildDir -ErrorAction SilentlyContinue

Write-Host "Output directory: $OutputDir"
Remove-Item -Recurse -Force $OutputDir -ErrorAction SilentlyContinue

Write-Host "[1/1] Removed build and output directories" -ForegroundColor Green