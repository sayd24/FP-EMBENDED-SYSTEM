# Perhitungan Estimasi Masa Pakai Baterai

Proyek: [ESP32 Monitoring Tandon Terintegrasi](../README.md)

| Nama | NRP |
|---|---|
| Muhammad Sayyid Tsabit | 5024241013 |
| Alvis Shohan Fawwaz Nizar | 5024241019 |

## Data yang digunakan

Sumber data: `../data/riwayat_pengukuran.csv` dan video di `video/`.

- Kapasitas baterai asumsi: 2000 mAh.
- Active: 153,32 mA (rata-rata 10 sampel pada kelompok CSV pertama).
- Light-Sleep: 14,4 mA (pembacaan dari video).
- Deep-Sleep: 12,47 mA (rata-rata 12 sampel CSV).
- Durasi setiap fase pada sketch: 30 detik (`ESP32_Monitoring_Tandon_Terintegrasi.ino`).

## Perhitungan arus rata-rata

```
I_avg = (I_active × t_active + I_light × t_light + I_deep × t_deep) / (t_active + t_light + t_deep)
I_avg = ((153,32 × 30) + (14,4 × 30) + (12,47 × 30)) / 90
I_avg = 60,06 mA
```

## Estimasi waktu operasi

```
T = Kapasitas baterai / Arus rata-rata
T = 2000 / 60,06 = 33,30 jam
33,30 jam / 24 = 1,39 hari
```

**Hasil estimasi ideal: sekitar 33,3 jam atau 1,39 hari.**

## Catatan validitas

File CSV menunjukkan dua kelompok Active: 153,32 mA dan 14,23 mA. Karena selisihnya besar dan tidak ada keterangan perubahan kondisi pengukuran, keduanya tidak boleh dirata-ratakan menjadi satu nilai. Estimasi utama memakai kelompok pertama, yang sejalan dengan pembacaan video Active sekitar 146-149 mA (`video/arus_active.mp4`). Pada kelompok kedua kolom jarak berisi `-` (belum ada pembacaan sensor valid), sehingga kondisinya memang berbeda dari kelompok pertama; penyebab pastinya belum terbukti.

Light-Sleep sekitar 14,4 mA berasal dari video (`video/arus_light_sleep.mp4`, terbaca 14,3-14,4 mA), bukan seri sampel CSV. Deep-Sleep memakai rata-rata CSV 12,47 mA; video (`video/arus_deep_sleep.mp4`) memperlihatkan 12,5 mA, sejalan dengan rata-rata CSV.

Angka 33,3 jam adalah estimasi ideal berdasarkan arus dan durasi fase pada sketch. Hasil nyata dapat lebih rendah karena rugi regulator, kapasitas efektif baterai, kondisi baterai, dan arus transisi.

**Penting:** sketch saat ini mengatur Deep-Sleep 30 detik (`30000000ULL`), bukan 2 menit. Bila spesifikasi tugas mewajibkan 2 menit, kode perlu disesuaikan dan hasil dinyatakan sebagai hasil konfigurasi baru hanya setelah benar-benar diuji.
