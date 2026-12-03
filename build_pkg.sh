#!/usr/bin/env bash
set -e
echo "[1/2] Menyiapkan Docker image PS3 Toolchain (PSL1GHT)..."
docker build -t ps3fm-builder .
echo "[2/2] Mengompilasi NASIVA_STORAGE.pkg..."
docker run --rm -v "$PWD:/src" ps3fm-builder make clean pkg
echo "SELESAI: $PWD/NASIVA_STORAGE.pkg"
