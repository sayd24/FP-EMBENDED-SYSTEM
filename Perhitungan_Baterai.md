# Perhitungan Estimasi Masa Pakai Baterai

## Data yang digunakan

- Kapasitas baterai asumsi: 2000 mAh.
- Active: 153,32 mA (rata-rata 10 sampel pada kelompok CSV pertama).
- Light-Sleep: 14,4 mA (pembacaan dari video).
- Deep-Sleep: 12,47 mA (rata-rata 12 sampel CSV).
- Durasi setiap fase pada sketch: 30 detik.

## Perhitungan arus rata-rata

I_avg = (I_active × t_active + I_light × t_light + I_deep × t_deep) / (t_active + t_light + t_deep)

I_avg = ((153,32 × 30) + (14,4 × 30) + (12,47 × 30)) / 90

I_avg = 60,06 mA

## Estimasi waktu operasi

T = Kapasitas baterai / Arus rata-rata

T = 2000 / 60,06 = 33,30 jam

33,30 jam / 24 = 1,39 hari

**Hasil estimasi ideal: sekitar 33,3 jam atau 1,39 hari.**

## Catatan validitas

File CSV menunjukkan dua kelompok Active: 153,32 mA dan 14,23 mA. Karena selisihnya besar dan tidak ada keterangan perubahan kondisi pengukuran, keduanya tidak boleh dirata-ratakan menjadi satu nilai. Estimasi utama memakai kelompok pertama, yang juga sejalan dengan pembacaan video Active sekitar 154,4 mA.

Pembacaan Light-Sleep sekitar 14,4 mA berasal dari video, bukan seri sampel CSV. Deep-Sleep menggunakan rata-rata CSV 12,47 mA; video memperlihatkan pembacaan sesaat sekitar 13,3 mA.

Angka 33,3 jam adalah estimasi ideal berdasarkan arus dan durasi fase yang tercantum pada sketch. Hasil nyata dapat lebih rendah karena rugi regulator, kapasitas baterai efektif, kondisi baterai, dan arus transisi.

**Penting:** sketch saat ini mengatur Deep-Sleep 30 detik (`30000000ULL`), bukan 2 menit. Bila spesifikasi tugas mewajibkan 2 menit, kode perlu disesuaikan dan hasil pengukuran perlu dinyatakan sebagai hasil konfigurasi baru hanya setelah benar-benar diuji.
