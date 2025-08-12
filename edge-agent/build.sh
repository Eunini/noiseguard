#!/bin/bash

# NoiseGuard Edge Agent Build Script

set -e

echo "Building NoiseGuard Edge Agent..."

# Check dependencies
echo "Checking dependencies..."

# Check for required packages
PACKAGES="build-essential cmake libportaudio2 libportaudio-ocaml-dev libsqlite3-dev libcjson-dev libmicrohttpd-dev"

for package in $PACKAGES; do
    if ! dpkg -l | grep -q "^ii  $package "; then
        echo "Installing $package..."
        sudo apt-get update
        sudo apt-get install -y $package
    fi
done

# Create build directory
mkdir -p build
cd build

# Configure with CMake
echo "Configuring build..."
cmake ..

# Build
echo "Building..."
make -j$(nproc)

echo "Build complete!"
echo "Executable: ./noiseguard"
echo ""
echo "To install system-wide:"
echo "  sudo make install"
echo ""
echo "To create systemd service:"
echo "  sudo ../scripts/install-service.sh"
