# ESP32 Monitoring Tandon Terintegrasi

**Disusun oleh:**

| Nama | NRP |
|---|---|
| Muhammad Sayyid Tsabit | 5024241013 |
| Alvis Shohan Fawwaz Nizar | 5024241019 |

**Repositori:** [github.com/sayd24/FP-EMBENDED-SYSTEM](https://github.com/sayd24/FP-EMBENDED-SYSTEM)

```bash
git clone https://github.com/sayd24/FP-EMBENDED-SYSTEM.git
```

Proyek monitoring level air menggunakan ESP32 dan sensor ultrasonik HC-SR04. Sistem menyediakan halaman web lokal melalui Wi-Fi Access Point, menampilkan hasil pembacaan jarak, menyimpan riwayat ke LittleFS dalam format CSV, dan menyediakan fase Active, Light-Sleep, serta Deep-Sleep.

## Daftar Isi

1. [Struktur repositori](#1-struktur-repositori)
2. [Fitur](#2-fitur)
3. [Perangkat keras](#3-perangkat-keras)
4. [Konfigurasi firmware](#4-konfigurasi-firmware)
5. [Cara menjalankan](#5-cara-menjalankan)
6. [Endpoint web server](#6-endpoint-web-server)
7. [Struktur penyimpanan](#7-struktur-penyimpanan)
8. [Ringkasan hasil pengujian](#8-ringkasan-hasil-pengujian)
9. [Estimasi masa pakai baterai](#9-estimasi-masa-pakai-baterai-2000-mah)
10. [Catatan pengembangan](#10-catatan-pengembangan)

## 1. Struktur repositori

```
ESP32_Monitoring_Tandon_Terintegrasi/
├── ESP32_Monitoring_Tandon_Terintegrasi.ino   # firmware utama
├── README.md                                  # dokumentasi ini
├── Laporan_ESP32_Tandon.tex                   # laporan LaTeX (sumber)
├── Laporan_ESP32_Tandon.pdf                   # hasil kompilasi laporan
├── data/
│   └── riwayat_pengukuran.csv                 # data arus hasil unduhan dari dashboard
└── docs/
    ├── Perhitungan_Baterai.md                 # rincian perhitungan estimasi baterai
    ├── foto/
    │   ├── rangkaian.jpeg                     # rangkaian ESP32 + HC-SR04
    │   ├── setup_pengukuran_arus.jpeg         # multimeter terpasang seri ke catu daya
    │   ├── uji_wadah_air.jpeg                 # uji level air pada gelas
    │   ├── dashboard_level_air.jpeg           # tampilan dashboard (70,4 %)
    │   └── jarak/                             # jarak_{5,10,15,20,25}cm_setup / _serial.jpeg
    └── video/
        ├── arus_active.mp4
        ├── arus_light_sleep.mp4
        └── arus_deep_sleep.mp4
```

> Arduino IDE mewajibkan file `.ino` berada di dalam folder dengan nama yang sama persis dengan nama sketch. Karena itu folder induk dan file `.ino` sama-sama bernama `ESP32_Monitoring_Tandon_Terintegrasi`.

Path pada perangkat (di dalam LittleFS ESP32, bukan di komputer) dijelaskan pada [bagian 7](#7-struktur-penyimpanan).

## 2. Fitur

- Pembacaan jarak menggunakan HC-SR04.
- Perhitungan tinggi dan persentase air berdasarkan kalibrasi wadah.
- Web dashboard untuk memantau fase, jarak, rata-rata, jumlah pembacaan, dan sisa waktu.
- Wi-Fi Access Point untuk mengakses dashboard tanpa router.
- Penyimpanan riwayat pengukuran pada `/riwayat.csv` dan log pada `/log.txt`.
- Unduh riwayat sebagai `riwayat_pengukuran.csv` dari dashboard.
- Input arus hasil pengukuran multimeter melalui dashboard.
- Mode manual dan mode otomatis.
- Light-Sleep dan Deep-Sleep dengan timer wake-up.

## 3. Perangkat keras

| Komponen | Koneksi |
|---|---|
| ESP32 | Board utama |
| HC-SR04 TRIG | GPIO 14 |
| HC-SR04 ECHO | GPIO 34 |
| LED indikator | GPIO 2 |
| HC-SR04 VCC dan GND | Sesuaikan dengan modul dan rangkaian |

<p align="center"><img src="docs/foto/rangkaian.jpeg" alt="Rangkaian ESP32 dan HC-SR04" height="360"><br><em>Gambar 1. Rangkaian ESP32 dan sensor HC-SR04 pada breadboard.</em></p>

**Catatan keselamatan rangkaian:** pin ECHO HC-SR04 umumnya menghasilkan sinyal 5 V, sedangkan GPIO ESP32 tidak 5 V tolerant. Gunakan pembagi tegangan atau level shifter sebelum menghubungkan ECHO ke GPIO 34. Pastikan GND sensor dan ESP32 tersambung bersama.

## 4. Konfigurasi firmware

Semua nilai berikut diambil dari `ESP32_Monitoring_Tandon_Terintegrasi.ino`.

| Parameter | Nilai pada sketch |
|---|---:|
| `TRIG_PIN` | GPIO 14 |
| `ECHO_PIN` | GPIO 34 |
| `LED_PIN` | GPIO 2 |
| `DURASI_ACTIVE` | 30 detik (`30000` ms) |
| `DURASI_LIGHT_SLEEP` | 30 detik (`30000` ms) |
| `DURASI_DEEP_SLEEP` | 30 detik (`30000000ULL` µs) |
| `INTERVAL_SENSOR` | 100 ms |
| `INTERVAL_LOG` | 1 detik (`1000` ms) |
| `JARAK_CUP_KOSONG_CM` | 12,0 cm |
| `JARAK_CUP_PENUH_CM` | 2,0 cm |
| `AP_SSID` | `ESP32_BARU` |
| `AP_PASSWORD` | `esp32wifi` |

Kalibrasi wadah: tinggi air maksimum = 12,0 − 2,0 = 10,0 cm. Tinggi air = 12,0 − jarak terukur (dibatasi 0 sampai 10 cm), dan persentase = tinggi air / 10,0 × 100. Ubah kedua konstanta kalibrasi sesuai ukuran wadah yang dipakai.

Deep-Sleep ditetapkan dalam mikrodetik, sehingga `30000000ULL` berarti 30 detik. Dokumentasi ini tidak menyatakan Deep-Sleep 2 menit. Jika ketentuan tugas meminta 2 menit, ubah konstanta menjadi `120000000ULL`, unggah ulang, dan ukur ulang arus dengan konfigurasi tersebut sebelum mengklaim hasilnya.

## 5. Cara menjalankan

1. Buka `ESP32_Monitoring_Tandon_Terintegrasi/ESP32_Monitoring_Tandon_Terintegrasi.ino` menggunakan Arduino IDE.
2. Pilih board ESP32 yang sesuai dan port yang benar.
3. Pastikan Arduino-ESP32 Core yang digunakan kompatibel dengan fungsi pada sketch (`WebServer.h`, `LittleFS.h`, `esp_sleep.h`).
4. Hubungkan rangkaian sensor dengan benar, termasuk pembagi tegangan pada pin ECHO.
5. Unggah sketch ke ESP32.
6. Hubungkan ponsel/laptop ke Wi-Fi `ESP32_BARU` dengan password `esp32wifi`.
7. Buka `http://192.168.4.1` pada browser.
8. Gunakan tombol mode manual atau otomatis pada dashboard.

Saat ESP32 memasuki mode tidur, Wi-Fi dimatikan sehingga dashboard tidak dapat diakses sementara. Pada Deep-Sleep, ESP32 melakukan boot ulang setelah timer membangunkannya.

## 6. Endpoint web server

| Method | Path | Fungsi |
|---|---|---|
| GET | `/` | Halaman dashboard |
| GET | `/status` | Status fase dan pembacaan terkini |
| GET | `/logs` | Isi log aktivitas |
| GET | `/data` | Data riwayat |
| POST | `/save` | Simpan data riwayat (termasuk input arus) |
| GET | `/download` | Unduh `riwayat_pengukuran.csv` |
| GET | `/clear` | Hapus riwayat CSV |
| GET | `/run` | Jalankan fase/mode yang dipilih |
| GET | `/restart` | Mulai ulang perangkat |

## 7. Struktur penyimpanan

File berikut berada di filesystem LittleFS pada flash ESP32:

- `/riwayat.csv`: berisi kolom `No,Fase,Waktu_detik,Arus_mA,Jarak_cm`.
- `/log.txt`: pesan aktivitas firmware. Ukurannya dibatasi agar LittleFS tidak cepat penuh.

Catatan format: kolom `Waktu_detik` diisi dari `millis() / 1000` dengan akhiran teks " detik" (misalnya `45 detik`). Jarak hanya dicatat saat fase Active; fase lain diisi `-`.

Sketch menggunakan `LittleFS.begin(true)`. Parameter `true` memungkinkan format otomatis jika mount gagal, sehingga data LittleFS yang tersimpan sebelumnya dapat terhapus ketika terjadi kegagalan mount.

## 8. Ringkasan hasil pengujian

### Pengujian jarak

| Jarak acuan | Pembacaan serial |
|---:|---:|
| 5 cm | 5,02 cm |
| 10 cm | 10,05 cm |
| 15 cm | 14,97 cm |
| 20 cm | 20,00 cm |
| 25 cm | 24,97 cm |

Foto pengujian (kiri: posisi sensor terhadap penggaris, kanan: Serial Monitor):

<table>
  <tr><th>Jarak acuan</th><th>Setup (penggaris)</th><th>Serial Monitor</th></tr>
  <tr>
    <td align="center"><b>5 cm</b></td>
    <td align="center"><img src="docs/foto/jarak/jarak_5cm_setup.jpeg" alt="Setup 5 cm" height="280"></td>
    <td align="center"><img src="docs/foto/jarak/jarak_5cm_serial.jpeg" alt="Serial 5 cm" height="280"></td>
  </tr>
  <tr>
    <td align="center"><b>10 cm</b></td>
    <td align="center"><img src="docs/foto/jarak/jarak_10cm_setup.jpeg" alt="Setup 10 cm" height="280"></td>
    <td align="center"><img src="docs/foto/jarak/jarak_10cm_serial.jpeg" alt="Serial 10 cm" height="280"></td>
  </tr>
  <tr>
    <td align="center"><b>15 cm</b></td>
    <td align="center"><img src="docs/foto/jarak/jarak_15cm_setup.jpeg" alt="Setup 15 cm" height="280"></td>
    <td align="center"><img src="docs/foto/jarak/jarak_15cm_serial.jpeg" alt="Serial 15 cm" height="280"></td>
  </tr>
  <tr>
    <td align="center"><b>20 cm</b></td>
    <td align="center"><img src="docs/foto/jarak/jarak_20cm_setup.jpeg" alt="Setup 20 cm" height="280"></td>
    <td align="center"><img src="docs/foto/jarak/jarak_20cm_serial.jpeg" alt="Serial 20 cm" height="280"></td>
  </tr>
  <tr>
    <td align="center"><b>25 cm</b></td>
    <td align="center"><img src="docs/foto/jarak/jarak_25cm_setup.jpeg" alt="Setup 25 cm" height="280"></td>
    <td align="center"><img src="docs/foto/jarak/jarak_25cm_serial.jpeg" alt="Serial 25 cm" height="280"></td>
  </tr>
</table>

Bukti: `docs/foto/jarak/jarak_<N>cm_setup.jpeg` (penggaris) dan `docs/foto/jarak/jarak_<N>cm_serial.jpeg` (Serial Monitor). Angka tabel adalah nilai *Median* pada Serial Monitor. Tampilan serial itu memakai sketch uji terpisah (5 kali ping per siklus, keluaran `Valid=5/5 | Median=...`), bukan keluaran sketch utama di repositori ini. Pada foto 15 cm, nilai Median bergeser antara 14,97 dan 14,99 cm.

### Pengujian level air

Pada `docs/foto/dashboard_level_air.jpeg`, dashboard menampilkan jarak permukaan 4,96 cm, tinggi air 7,04 cm, dan 70,4 %. Ini sesuai rumus kalibrasi: 12,0 − 4,96 = 7,04 cm, lalu 7,04 / 10,0 × 100 = 70,4 %. 
<p align="center"><img src="docs/foto/uji_wadah_air.jpeg" alt="Uji wadah air" height="380">&nbsp;&nbsp;<img src="docs/foto/dashboard_level_air.jpeg" alt="Dashboard level air" height="380"><br><em>Gambar 2. Uji wadah air (kiri) dan tampilan dashboard (kanan).</em></p>


### Pengukuran arus

<p align="center"><img src="docs/foto/setup_pengukuran_arus.jpeg" alt="Setup pengukuran arus" height="360"><br><em>Gambar 3. Setup pengukuran arus: multimeter dipasang seri pada jalur catu daya ESP32.</em></p>

Video pengukuran: [Active](docs/video/arus_active.mp4) · [Light-Sleep](docs/video/arus_light_sleep.mp4) · [Deep-Sleep](docs/video/arus_deep_sleep.mp4)

Sumber: `data/riwayat_pengukuran.csv` (32 baris) dan video di `docs/video/`. Rata-rata dihitung ulang dari CSV. Data CSV memiliki dua kelompok pengukuran Active yang berbeda, dan keduanya tidak digabung karena selisihnya sangat besar.

| Fase/kelompok | Rata-rata CSV | Rentang | Keterangan |
|---|---:|---:|---|
| Active kelompok 1 (No 1-10) | 153,32 mA | 144,1-170,0 mA | Kolom jarak terisi 7,10 cm |
| Active kelompok 2 (No 11-20) | 14,23 mA | 14,2-14,3 mA | Kolom jarak `-`; kondisi pengukuran tidak terdokumentasi |
| Deep-Sleep (No 21-32) | 12,47 mA | 12,4-12,5 mA | 12 sampel |
| Light-Sleep | sekitar 14,4 mA | - | Hanya dari video, tidak ada sampel CSV |

Pembacaan multimeter yang terlihat pada video: Active sekitar 146-149 mA (contoh 148,6 dan 146,3 mA), Light-Sleep 14,3-14,4 mA, Deep-Sleep 12,5 mA. Pembacaan video Active sejalan dengan kelompok 1, bukan kelompok 2.

Pada kelompok 2, kolom jarak berisi `-`. Menurut kode, jarak hanya dicatat jika fase Active dan sudah ada pembacaan jarak yang valid, jadi pada kelompok itu belum ada pembacaan sensor. Ini petunjuk, bukan kesimpulan: penyebab arus rendah 14 mA belum terbukti dan perlu dicek ulang.

## 9. Estimasi masa pakai baterai 2000 mAh

Rincian lengkap ada di [`docs/Perhitungan_Baterai.md`](docs/Perhitungan_Baterai.md). Estimasi utama memakai Active kelompok 1 (153,32 mA), Light-Sleep 14,4 mA, dan Deep-Sleep 12,47 mA, masing-masing 30 detik per fase.

```
I_avg = (153,32 × 30 + 14,4 × 30 + 12,47 × 30) / 90 ≈ 60,06 mA
Waktu = 2000 mAh / 60,06 mA ≈ 33,3 jam ≈ 1,39 hari
```

### Batasan estimasi

- Ini estimasi matematis, bukan hasil uji baterai langsung.
- Kapasitas aktual, efisiensi regulator, kondisi baterai, kualitas catu daya, dan arus saat transisi dapat mengubah hasil.
- Arus 12–14 mA pada fase tidur adalah arus sistem/board yang diukur, bukan arus chip ESP32 saja.
- Active kelompok 2 (14,23 mA) sangat berbeda dari kelompok 1. Tanpa catatan perubahan rangkaian atau metode ukur, kelompok itu tidak dipakai untuk estimasi utama.
- Light-Sleep hanya didukung pembacaan video (14,3-14,4 mA), sehingga kualitas datanya lebih rendah daripada fase yang punya sampel CSV.

## 10. Catatan pengembangan

Firmware yang didokumentasikan menjalankan setiap fase selama 30 detik. Jika spesifikasi tugas mensyaratkan Deep-Sleep 120 detik, sesuaikan kode dan ulangi pengukuran arus untuk konfigurasi akhir. Jangan mencampur hasil pengukuran dari konfigurasi durasi yang berbeda.
