@echo off
chcp 65001 >nul
title Build NASIVA STORAGE (nasivabekasi.com) (.PKG)

echo ============================================================
echo   NASIVA STORAGE (nasivabekasi.com) - Auto Builder (.PKG via Docker)
echo ============================================================
echo.

docker --version >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Docker Desktop belum terpasang atau belum berjalan!
    echo Unduh Docker Desktop: https://www.docker.com/products/docker-desktop/
    pause
    exit /b 1
)

echo [1/2] Menyiapkan Docker image PS3 Toolchain (PSL1GHT)...
docker build -t ps3fm-builder .
if errorlevel 1 (
    echo [ERROR] Gagal membuat Docker image. Pastikan internet aktif.
    pause
    exit /b 1
)

echo.
echo [2/2] Mengompilasi source code menjadi NASIVA_STORAGE.pkg...
docker run --rm -v "%cd%:/src" ps3fm-builder make clean pkg
if errorlevel 1 (
    echo [ERROR] Kompilasi gagal. Cek log di atas.
    pause
    exit /b 1
)

if exist "NASIVA_STORAGE.pkg" (
    echo.
    echo ============================================================
    echo   BERHASIL! File siap instal di PS3:
    echo   %cd%\NASIVA_STORAGE.pkg
    echo ============================================================
)
pause
