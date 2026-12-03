# NASIVA STORAGE (nasivabekasi.com) (PSL1GHT)

Aplikasi File Manager dua panel untuk PlayStation 3 (CFW / HEN) yang dirancang khusus agar **progress bar tidak bug / tidak mentok di 100%** saat menyalin banyak file ISO berukuran besar (> 4 GB) sekaligus.

## Perbaikan Utama pada Progress Bar
1. **Reset eksplisit per file (`current_file_copied = 0`):** Setiap kali antrean berpindah ke game ISO ke-2, ke-3, dan seterusnya, penghitung byte file aktif langsung di-reset ke `0` sebelum file dibuka.
2. **Perhitungan 64-bit (`uint64_t`):** Menghindari *integer overflow* 32-bit ketika total ukuran beberapa ISO melebihi 4 GB.
3. **Dual Progress Bar langsung di framebuffer RSX:** Menampilkan **Progres File Aktif (0–100%)** dan **Progres Total Antrean (0–100%)** secara terpisah, lengkap dengan kecepatan transfer (MB/s) dan estimasi sisa waktu (ETA).

## Cara Build ke `.PKG` di PC (via Docker)
1. Pastikan **Docker Desktop** sudah terpasang dan berjalan.
2. Di Windows, klik dua kali **`build_pkg.bat`** (atau di Linux/macOS jalankan `bash build_pkg.sh`).
3. Setelah selesai, file **`NASIVA_STORAGE.pkg`** akan muncul di folder ini dan siap diinstal ke PS3 lewat *Package Manager*.

## Kontrol di PS3 (DualShock 3)
- **Atas / Bawah:** Pindah kursor file/folder
- **L1 / R1:** Pindah panel aktif (Kiri / Kanan)
- **X (Cross):** Buka folder
- **O (Circle):** Kembali ke folder atas / Batalkan penyalinan saat sedang berlangsung
- **Kotak (Square):** Tandai banyak game ISO sekaligus (`*`)
- **Segitiga (Triangle):** Salin file/folder yang ditandai ke panel sebelah
- **R2:** Hapus file/folder terpilih
- **START:** Keluar kembali ke XMB
