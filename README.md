# ESP32 Monitoring Tandon Terintegrasi

Proyek monitoring level air menggunakan ESP32 dan sensor ultrasonik HC-SR04. Sistem menyediakan halaman web lokal melalui Wi-Fi Access Point, menampilkan hasil pembacaan jarak, menyimpan riwayat ke LittleFS dalam format CSV, dan menyediakan pilihan fase Active, Light-Sleep, serta Deep-Sleep.

## 1. Fitur

- Pembacaan jarak menggunakan HC-SR04.
- Perhitungan tinggi dan persentase air berdasarkan kalibrasi wadah.
- Web dashboard untuk memantau fase, jarak, rata-rata, jumlah pembacaan, dan sisa waktu.
- Wi-Fi Access Point untuk mengakses dashboard tanpa router.
- Penyimpanan riwayat pengukuran pada `/riwayat.csv`.
- Penyimpanan log pada `/log.txt`.
- Input arus hasil pengukuran multimeter melalui dashboard.
- Mode manual dan mode otomatis.
- Penggunaan Light-Sleep dan Deep-Sleep dengan timer wake-up.

## 2. Perangkat keras

| Komponen | Koneksi |
|---|---|
| ESP32 | Board utama |
| HC-SR04 TRIG | GPIO 14 |
| HC-SR04 ECHO | GPIO 34 |
| LED indikator | GPIO 2 |
| HC-SR04 VCC dan GND | Sesuaikan dengan modul dan rangkaian |

**Catatan keselamatan rangkaian:** pin ECHO HC-SR04 umumnya menghasilkan sinyal 5 V, sedangkan GPIO ESP32 tidak 5 V tolerant. Gunakan pembagi tegangan/level shifter sebelum menghubungkan ECHO ke GPIO 34. Pastikan GND sensor dan ESP32 tersambung bersama.

## 3. Konfigurasi firmware

| Parameter | Nilai pada sketch |
|---|---:|
| TRIG | GPIO 14 |
| ECHO | GPIO 34 |
| LED | GPIO 2 |
| Durasi Active | 30 detik |
| Durasi Light-Sleep | 30 detik |
| Durasi Deep-Sleep | 30 detik |
| Interval pembacaan sensor | 100 ms |
| Interval log | 1 detik |
| SSID AP | `ESP32_BARU` |
| Password AP | `esp32wifi` |

Durasi Deep-Sleep ditetapkan dalam mikrodetik melalui `DURASI_DEEP_SLEEP = 30000000ULL`, sehingga nilainya adalah 30 detik. Jangan menuliskan bahwa sketch ini menggunakan Deep-Sleep 2 menit. Jika ketentuan tugas meminta 2 menit, ubah konstanta menjadi `120000000ULL`, unggah ulang, dan lakukan pengukuran dengan konfigurasi tersebut sebelum mengklaim hasilnya.

## 4. Cara menjalankan

1. Buka `ESP32_Monitoring_Tandon_Terintegrasi.ino` menggunakan Arduino IDE.
2. Pilih board ESP32 yang sesuai dan port yang benar.
3. Pastikan Arduino-ESP32 Core yang digunakan kompatibel dengan fungsi pada sketch.
4. Hubungkan rangkaian sensor dengan benar, termasuk pembagi tegangan pada pin ECHO.
5. Unggah sketch ke ESP32.
6. Hubungkan ponsel/laptop ke Wi-Fi `ESP32_BARU` dengan password `esp32wifi`.
7. Buka alamat `http://192.168.4.1` pada browser.
8. Gunakan tombol mode manual atau otomatis pada dashboard.

Saat ESP32 memasuki mode tidur, Wi-Fi dimatikan sehingga dashboard tidak dapat diakses sementara. Pada Deep-Sleep, ESP32 melakukan boot ulang setelah timer membangunkannya.

## 5. Struktur penyimpanan

- `/riwayat.csv`: nomor data, fase, waktu, arus, dan jarak.
- `/log.txt`: pesan aktivitas firmware.

Sketch menggunakan `LittleFS.begin(true)`. Parameter `true` memungkinkan format otomatis jika proses mount gagal. Konsekuensinya, data LittleFS yang sebelumnya tersimpan dapat terhapus ketika terjadi kegagalan mount.

## 6. Ringkasan hasil pengujian yang tersedia

### Pengujian jarak

| Jarak acuan | Pembacaan serial |
|---:|---:|
| 5 cm | 5,02 cm |
| 10 cm | 10,05 cm |
| 15 cm | 14,97 cm |
| 20 cm | 20,00 cm |
| 25 cm | 24,97 cm |

Angka di atas merupakan pembacaan yang terlihat pada dokumentasi Serial Monitor yang disediakan.

### Pengukuran arus

Data CSV memiliki dua kelompok pengukuran Active yang berbeda. Keduanya tidak digabung karena perbedaannya sangat besar.

| Fase/kelompok | Rata-rata | Keterangan |
|---|---:|---|
| Active kelompok 1 | 153,32 mA | 10 sampel CSV |
| Active kelompok 2 | 14,23 mA | 10 sampel CSV; kondisi pengukuran berbeda/tidak terjelaskan |
| Light-Sleep | sekitar 14,4 mA | Pembacaan dari video, bukan kumpulan sampel CSV |
| Deep-Sleep | 12,47 mA | Rata-rata 12 sampel CSV |

Video pengukuran memperlihatkan pembacaan sesaat sekitar 154,4 mA untuk Active, 14,4 mA untuk Light-Sleep, dan 13,3 mA untuk Deep-Sleep. Angka video Deep-Sleep berbeda dari rata-rata CSV; untuk perhitungan di bawah digunakan rata-rata CSV 12,47 mA.

## 7. Estimasi masa pakai baterai 2000 mAh

Estimasi utama menggunakan Active kelompok 1 (153,32 mA), Light-Sleep 14,4 mA, dan Deep-Sleep 12,47 mA. Ketiga fase diasumsikan berlangsung masing-masing 30 detik, sesuai konstanta pada sketch.

Arus rata-rata satu siklus:

`I_avg = (I_active × 30 + I_light × 30 + I_deep × 30) / 90`

`I_avg = (153,32 × 30 + 14,4 × 30 + 12,47 × 30) / 90`

`I_avg ≈ 60,06 mA`

Estimasi ideal:

`Waktu = Kapasitas baterai / Arus rata-rata`

`Waktu = 2000 mAh / 60,06 mA ≈ 33,3 jam`

Jadi estimasi idealnya sekitar **33,3 jam atau 1,39 hari**.

### Batasan estimasi

- Ini estimasi matematis, bukan hasil uji baterai langsung.
- Kapasitas baterai aktual, efisiensi regulator, kondisi baterai, kualitas catu daya, dan arus saat transisi dapat mengubah hasil.
- Arus 12–14 mA pada fase tidur adalah arus sistem/board yang diukur, bukan arus chip ESP32 saja.
- Active kelompok 2 (14,23 mA) sangat berbeda dari kelompok 1 (153,32 mA). Jika kelompok 2 yang benar-benar mewakili kondisi operasi, estimasi akan jauh lebih lama. Namun, tanpa catatan perubahan rangkaian atau metode ukur, kelompok itu tidak dipakai untuk estimasi utama.
- Light-Sleep hanya didukung pembacaan video sekitar 14,4 mA, sehingga kualitas datanya lebih rendah daripada fase dengan sampel CSV.

## 8. Catatan pengembangan

Untuk laporan akhir, cantumkan bahwa firmware yang didokumentasikan menjalankan masing-masing fase selama 30 detik. Jika spesifikasi tugas mensyaratkan Deep-Sleep 120 detik, sesuaikan kode dan ulangi pengukuran arus untuk konfigurasi akhir. Jangan mencampur hasil pengukuran dari konfigurasi durasi yang berbeda.
