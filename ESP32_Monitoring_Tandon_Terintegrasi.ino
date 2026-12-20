
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <esp_sleep.h>

// =====================================================
// 1. KONFIGURASI PIN
// =====================================================

#define TRIG_PIN 14
#define ECHO_PIN 34
#define LED_PIN  2

// =====================================================
// 2. WIFI ACCESS POINT
// =====================================================

const char* AP_SSID = "ESP32_BARU";
const char* AP_PASSWORD = "esp32wifi";

WebServer server(80);

// =====================================================
// 3. DURASI PENGUKURAN
// =====================================================

// Ubah sesuai kebutuhan
const unsigned long DURASI_ACTIVE = 30000;
const unsigned long DURASI_LIGHT_SLEEP = 30000;
const uint64_t DURASI_DEEP_SLEEP = 30000000ULL;

// Interval pembacaan sensor
const unsigned long INTERVAL_SENSOR = 100;

// Interval log sensor ke Serial dan web
const unsigned long INTERVAL_LOG = 1000;

// Kalibrasi cup/tandon (ubah sesuai ukuran cup)
const float JARAK_CUP_KOSONG_CM = 12.0; // Sensor ke dasar cup saat kosong
const float JARAK_CUP_PENUH_CM  = 2.0;  // Sensor ke permukaan saat batas penuh

// File LittleFS
const char* FILE_CSV = "/riwayat.csv";
const char* FILE_LOG = "/log.txt";

// =====================================================
// 4. DATA YANG BERTAHAN SAAT DEEP-SLEEP
// =====================================================

RTC_DATA_ATTR char faseTerakhir[30] = "Belum dimulai";

RTC_DATA_ATTR float jarakTerakhir = -1;
RTC_DATA_ATTR float jarakRataRata = -1;

RTC_DATA_ATTR int jumlahPembacaan = 0;

// Tahapan mode otomatis:
// 0 = tidak menjalankan mode otomatis
// 1 = sedang Active
// 2 = setelah Light-Sleep, lanjut Deep-Sleep
// 3 = setelah Deep-Sleep, otomatis selesai
RTC_DATA_ATTR int autoStage = 0;

// =====================================================
// 5. VARIABEL PROGRAM
// =====================================================

bool filesystemSiap = false;
bool serverAktif = false;

bool activeRunning = false;
bool pendingLightSleep = false;
bool pendingDeepSleep = false;

unsigned long waktuMulaiActive = 0;
unsigned long waktuSensorTerakhir = 0;
unsigned long waktuLogTerakhir = 0;

float totalJarak = 0;

// Data level air
float tinggiAirCm = 0;
float persenAir = 0;

// =====================================================
// 6. FUNGSI LOG SERIAL + WEB
// =====================================================

// Semua pesan melalui fungsi ini akan muncul di:
// 1. Serial Monitor
// 2. Panel Log Serial di halaman web
// 3. File log LittleFS

void tambahLog(String pesan) {

  Serial.println(pesan);

  if (!filesystemSiap) {
    return;
  }

  // Batasi ukuran log agar LittleFS tidak cepat penuh
  if (LittleFS.exists(FILE_LOG)) {

    File lama = LittleFS.open(FILE_LOG, "r");

    if (lama) {

      size_t ukuran = lama.size();

      lama.close();

      if (ukuran > 16000) {

        LittleFS.remove(FILE_LOG);

        File baru = LittleFS.open(FILE_LOG, "w");

        if (baru) {
          baru.println("=== LOG BARU ===");
          baru.close();
        }

      }
    }
  }

  File file = LittleFS.open(FILE_LOG, "a");

  if (file) {
    file.print("[");
    file.print(millis() / 1000);
    file.print(" detik] ");
    file.println(pesan);
    file.close();
  }
}

// =====================================================
// 7. LED INDIKATOR
// =====================================================

void kedipLED(int jumlah) {

  for (int i = 0; i < jumlah; i++) {

    digitalWrite(LED_PIN, HIGH);
    delay(250);

    digitalWrite(LED_PIN, LOW);
    delay(250);

  }

  delay(300);
}

// =====================================================
// 8. SENSOR HC-SR04
// =====================================================

float ukurJarak() {

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  unsigned long durasi =
    pulseIn(ECHO_PIN, HIGH, 30000);

  if (durasi == 0) {
    return -1;
  }

  float jarak = durasi * 0.0343 / 2.0;

  return jarak;
}

// =====================================================
// 9. INISIALISASI LITTLEFS
// =====================================================

void siapkanFile() {

  if (!filesystemSiap) {
    return;
  }

  if (!LittleFS.exists(FILE_CSV)) {

    File file = LittleFS.open(FILE_CSV, "w");

    if (file) {

      file.println(
        "No,Fase,Waktu_detik,Arus_mA,Jarak_cm"
      );

      file.close();

      tambahLog("File riwayat CSV berhasil dibuat.");

    }
  }

  if (!LittleFS.exists(FILE_LOG)) {

    File file = LittleFS.open(FILE_LOG, "w");

    if (file) {

      file.println("=== LOG ESP32 ===");

      file.close();

    }
  }
}

// =====================================================
// 10. MENGHITUNG DATA CSV
// =====================================================

int hitungData() {

  if (!filesystemSiap) {
    return 0;
  }

  File file = LittleFS.open(FILE_CSV, "r");

  if (!file) {
    return 0;
  }

  int jumlah = 0;

  while (file.available()) {

    String baris = file.readStringUntil('\n');

    if (baris.length() > 0) {
      jumlah++;
    }

  }

  file.close();

  return jumlah > 0 ? jumlah - 1 : 0;
}

// =====================================================
// 11. HALAMAN WEB
// =====================================================

String halamanWeb() {

  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="id">

<head>

<meta charset="UTF-8">

<meta name="viewport"
content="width=device-width, initial-scale=1">

<title>ESP32 Monitoring</title>

<style>

* {
  box-sizing: border-box;
}

body {
  font-family: Arial, sans-serif;
  background: #f1f4f9;
  margin: 0;
  padding: 15px;
  color: #222;
}

.container {
  max-width: 950px;
  margin: auto;
}

.card {
  background: white;
  padding: 18px;
  border-radius: 12px;
  margin-bottom: 15px;
  box-shadow: 0 2px 8px rgba(0,0,0,0.08);
}

h2 {
  margin-top: 0;
  font-size: 20px;
}

h3 {
  margin-top: 0;
}

.status {
  background: #eaf2ff;
  padding: 14px;
  border-radius: 9px;
  line-height: 2;
}

.status b {
  color: #1556a8;
}

.nilai {
  font-weight: bold;
  color: #1769e0;
}

button {
  width: 100%;
  padding: 13px;
  border: none;
  border-radius: 8px;
  margin-top: 8px;
  cursor: pointer;
  font-size: 15px;
  color: white;
  background: #1769e0;
}

button:disabled {
  opacity: 0.5;
  cursor: not-allowed;
}

.active {
  background: #16834a;
}

.light {
  background: #d68a13;
}

.deep {
  background: #6542a5;
}

.auto {
  background: #1769e0;
}

.download {
  background: #16834a;
}

.delete {
  background: #d93025;
}

.reset {
  background: #555;
}

input, select {
  width: 100%;
  padding: 12px;
  margin-top: 7px;
  margin-bottom: 12px;
  border: 1px solid #ccc;
  border-radius: 7px;
  font-size: 15px;
}

.info {
  font-size: 13px;
  color: #555;
  line-height: 1.6;
}

.table-wrap {
  overflow-x: auto;
}

table {
  width: 100%;
  border-collapse: collapse;
  font-size: 13px;
  min-width: 550px;
}

th, td {
  border: 1px solid #ddd;
  padding: 9px;
  text-align: center;
}

th {
  background: #1769e0;
  color: white;
}

#pesan {
  margin-top: 12px;
  padding: 10px;
  border-radius: 7px;
  background: #eef3f8;
  display: none;
}

.logbox {
  background: #111827;
  color: #b7f7c5;
  padding: 13px;
  border-radius: 8px;
  height: 280px;
  overflow-y: auto;
  white-space: pre-wrap;
  overflow-wrap: anywhere;
  font-family: Consolas, monospace;
  font-size: 12px;
  line-height: 1.6;
}

.log-header {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 8px;
}

.log-header button {
  width: auto;
  padding: 8px 12px;
  margin: 0;
  font-size: 12px;
}

.tandon {
  width: 115px;
  height: 190px;
  border: 4px solid #52758b;
  border-radius: 10px;
  margin: 15px auto;
  position: relative;
  overflow: hidden;
  background: #e9f7ff;
}
.air {
  position: absolute;
  bottom: 0;
  width: 100%;
  height: 0%;
  background: #26a6e8;
  transition: height 0.4s;
}
.level-number {
  text-align: center;
  font-size: 28px;
  font-weight: bold;
  color: #1769e0;
  margin: 8px;
}

</style>

</head>

<body>

<div class="container">

<!-- ================================================= -->
<!-- STATUS -->
<!-- ================================================= -->

<div class="card">

<h2>Monitoring Pengukuran ESP32</h2>

<div class="status">

<b>Status Fase:</b>
<span class="nilai" id="fase">Memuat...</span>
<br>

<b>Status Pengukuran:</b>
<span class="nilai" id="statusPengukuran">Memuat...</span>
<br>

<b>Jarak Terakhir:</b>
<span class="nilai" id="jarak">-</span>
<br>

<b>Rata-rata Jarak:</b>
<span class="nilai" id="rata">-</span>
<br>

<b>Jumlah Pembacaan:</b>
<span class="nilai" id="jumlah">0</span>
<br>

<b>Sisa Waktu:</b>
<span class="nilai" id="sisaWaktu">-</span>
<br>

<b>Status LittleFS:</b>
<span class="nilai" id="fs">Memuat...</span>

</div>

<p class="info">
Pembacaan jarak HC-SR04 dilakukan ketika fase Active berjalan.
Data jarak diperbarui otomatis pada halaman ini.
</p>

</div>

<!-- ================================================= -->
<!-- ================================================= -->
<!-- MONITORING LEVEL AIR -->
<!-- ================================================= -->

<div class="card">
<h2>Monitoring Level Air</h2>
<p class="info">Level air dihitung dari jarak sensor ke permukaan air saat fase Active.</p>
<div class="tandon">
  <div class="air" id="visualAir"></div>
</div>
<div class="level-number" id="persenAir">0%</div>
<div class="status">
  <b>Tinggi Air:</b> <span class="nilai" id="tinggiAir">0 cm</span><br>
  <b>Jarak Permukaan:</b> <span class="nilai" id="jarakPermukaan">-</span><br>
  <b>Kondisi:</b> <span class="nilai" id="kondisiAir">Menunggu data</span>
</div>
</div>

<!-- LOG SERIAL -->
<!-- ================================================= -->

<div class="card">

<div class="log-header">

<h2>Log Serial ESP32</h2>

<button onclick="ambilLog()">
Refresh Log
</button>

</div>

<p class="info">
Panel ini menampilkan pesan yang sama dengan Serial Monitor
Arduino IDE. Log diperbarui otomatis setiap 1 detik.
</p>

<div class="logbox" id="logSerial">
Menunggu log ESP32...
</div>

</div>

<!-- ================================================= -->
<!-- MODE MANUAL -->
<!-- ================================================= -->

<div class="card">

<h2>Mode Manual</h2>

<p class="info">
Jalankan setiap fase secara terpisah.
Durasi awal setiap fase adalah 30 detik.
</p>

<button class="active"
onclick="jalankan('active')">

Jalankan Active

</button>

<button class="light"
onclick="jalankan('light')">

Jalankan Light-Sleep

</button>

<button class="deep"
onclick="jalankan('deep')">

Jalankan Deep-Sleep

</button>

</div>

<!-- ================================================= -->
<!-- MODE OTOMATIS -->
<!-- ================================================= -->

<div class="card">

<h2>Mode Otomatis</h2>

<p class="info">
Urutan pengukuran:
Active → Light-Sleep → Deep-Sleep.
ESP32 akan mengaktifkan Wi-Fi kembali setelah bangun.
</p>

<button class="auto"
onclick="jalankan('auto')">

Mulai Pengukuran Otomatis

</button>

</div>

<!-- ================================================= -->
<!-- INPUT ARUS -->
<!-- ================================================= -->

<div class="card">

<h2>Input Hasil Multimeter</h2>

<form id="formArus">

<label>Fase Pengukuran</label>

<select name="fase" id="faseInput">

<option value="Active">Active</option>

<option value="Light-Sleep">Light-Sleep</option>

<option value="Deep-Sleep">Deep-Sleep</option>

</select>

<label>Arus (mA)</label>

<input
type="number"
name="arus"
step="0.001"
min="0"
placeholder="Contoh: 12.500"
required
>

<button type="submit">
Simpan Hasil Pengukuran
</button>

</form>

<div id="pesan"></div>

</div>

<!-- ================================================= -->
<!-- RIWAYAT -->
<!-- ================================================= -->

<div class="card">

<h2>Riwayat Pengukuran</h2>

<div class="table-wrap">

<table>

<thead>

<tr>
<th>No</th>
<th>Fase</th>
<th>Waktu</th>
<th>Arus (mA)</th>
<th>Jarak (cm)</th>
</tr>

</thead>

<tbody id="riwayat">

<tr>
<td colspan="5">Memuat data...</td>
</tr>

</tbody>

</table>

</div>

<br>

<button class="download"
onclick="location.href='/download'">

Download CSV

</button>

<button class="delete"
onclick="if(confirm('Hapus seluruh riwayat?')) location.href='/clear'">

Hapus Riwayat

</button>

<button class="reset"
onclick="if(confirm('Restart ESP32?')) location.href='/restart'">

Restart ESP32

</button>

</div>

</div>

<script>

// =================================================
// STATUS PROSES
// =================================================

let sedangProses = false;

// =================================================
// MENJALANKAN FASE
// =================================================

async function jalankan(mode) {

  if (sedangProses) return;

  let nama = {
    active: "Active",
    light: "Light-Sleep",
    deep: "Deep-Sleep",
    auto: "Mode Otomatis"
  };

  if (!confirm("Jalankan " + nama[mode] + "?")) {
    return;
  }

  sedangProses = true;

  try {

    const response = await fetch("/run?mode=" + mode);

    const hasil = await response.text();

    alert(hasil);

  } catch(e) {

    alert("Koneksi terputus. Periksa koneksi ESP32.");

  }

  // Tombol diaktifkan kembali setelah estimasi waktu fase
  let tunggu = mode === "auto" ? 100000 : 40000;

  setTimeout(() => {

    sedangProses = false;

    updateData();
    ambilLog();

  }, tunggu);

}

// =================================================
// INPUT MULTIMETER
// =================================================

document.getElementById("formArus").addEventListener(
"submit",
async function(e) {

  e.preventDefault();

  const data = new FormData(this);

  try {

    const response = await fetch("/save", {
      method: "POST",
      body: data
    });

    const hasil = await response.text();

    const pesan = document.getElementById("pesan");

    pesan.style.display = "block";
    pesan.textContent = hasil;

    if (response.ok) {
      this.reset();
    }

    updateData();

  } catch(e) {

    alert("Gagal menyimpan data.");

  }

});

// =================================================
// UPDATE STATUS DAN TABEL
// =================================================

async function updateData() {

  try {

    const response = await fetch("/status");

    const data = await response.json();

    document.getElementById("fase").textContent =
      data.fase;

    document.getElementById("statusPengukuran").textContent =
      data.status;

    document.getElementById("jarak").textContent =
      data.jarak;

    document.getElementById("jarakPermukaan").textContent =
      data.jarak;

    document.getElementById("tinggiAir").textContent =
      data.tinggiAir + " cm";

    document.getElementById("persenAir").textContent =
      data.persenAir + "%";

    document.getElementById("visualAir").style.height =
      data.persenAir + "%";

    let kondisiAir = "Normal";
    if (data.persenAir <= 20) kondisiAir = "Air rendah";
    else if (data.persenAir >= 90) kondisiAir = "Hampir penuh";
    document.getElementById("kondisiAir").textContent =
      data.jumlah == "0" ? "Menunggu data" : kondisiAir;

    document.getElementById("rata").textContent =
      data.rata;

    document.getElementById("jumlah").textContent =
      data.jumlah;

    document.getElementById("sisaWaktu").textContent =
      data.sisa;

    document.getElementById("fs").textContent =
      data.fs;

    document.getElementById("faseInput").value =
      data.faseInput;

    const tabel = await fetch("/data");

    document.getElementById("riwayat").innerHTML =
      await tabel.text();

  } catch(e) {

    document.getElementById("fase").textContent =
      "Menunggu koneksi ESP32";

  }

}

// =================================================
// AMBIL LOG SERIAL DARI ESP32
// =================================================

async function ambilLog() {

  try {

    const response = await fetch("/logs?t=" + Date.now());

    const log = await response.text();

    const kotak = document.getElementById("logSerial");

    let dekatBawah =
      kotak.scrollHeight - kotak.scrollTop - kotak.clientHeight < 50;

    kotak.textContent = log;

    if (dekatBawah) {
      kotak.scrollTop = kotak.scrollHeight;
    }

  } catch(e) {

    document.getElementById("logSerial").textContent =
      "Tidak dapat mengambil log dari ESP32.";

  }

}

// =================================================
// UPDATE OTOMATIS
// =================================================

updateData();
ambilLog();

setInterval(updateData, 1000);
setInterval(ambilLog, 1000);

</script>

</body>
</html>
)rawliteral";

  return html;
}

// =====================================================
// 12. STATUS PENGUKURAN
// =====================================================

void handleStatus() {

  String jarak = jarakTerakhir < 0
    ? "Belum tersedia"
    : String(jarakTerakhir, 2) + " cm";

  String rata = jarakRataRata < 0
    ? "Belum tersedia"
    : String(jarakRataRata, 2) + " cm";

  String status = activeRunning
    ? "Sedang berjalan"
    : "Siap / Tidak berjalan";

  unsigned long sisa = 0;

  if (activeRunning) {

    unsigned long berjalan =
      millis() - waktuMulaiActive;

    if (berjalan < DURASI_ACTIVE) {
      sisa = (DURASI_ACTIVE - berjalan) / 1000;
    }

  }

  String fase = String(faseTerakhir);

  String faseInput = "Active";

  if (fase.indexOf("Light-Sleep") >= 0) {
    faseInput = "Light-Sleep";
  }

  if (fase.indexOf("Deep-Sleep") >= 0) {
    faseInput = "Deep-Sleep";
  }

  String json = "{";

  json += "\"fase\":\"" + fase + "\",";
  json += "\"status\":\"" + status + "\",";
  json += "\"jarak\":\"" + jarak + "\",";
  json += "\"rata\":\"" + rata + "\",";
  json += "\"jumlah\":\"" + String(jumlahPembacaan) + "\",";
  json += "\"sisa\":\"" + String(sisa) + " detik\",";
  json += "\"fs\":\"";
  json += filesystemSiap ? "Siap" : "Gagal";
  json += "\",";
  json += "\"faseInput\":\"" + faseInput + "\",";
  json += "\"tinggiAir\":\"" + String(tinggiAirCm, 2) + "\",";
  json += "\"persenAir\":\"" + String(persenAir, 1) + "\"";

  json += "}";

  server.sendHeader("Cache-Control", "no-store");

  server.send(200, "application/json", json);
}

// =====================================================
// 13. ENDPOINT LOG SERIAL UNTUK WEB
// =====================================================

void handleLogs() {

  if (!filesystemSiap) {

    server.send(
      500,
      "text/plain",
      "LittleFS tidak tersedia."
    );

    return;
  }

  if (!LittleFS.exists(FILE_LOG)) {

    server.send(
      200,
      "text/plain",
      "Belum ada log ESP32."
    );

    return;
  }

  File file = LittleFS.open(FILE_LOG, "r");

  if (!file) {

    server.send(
      500,
      "text/plain",
      "Gagal membaca file log."
    );

    return;
  }

  server.sendHeader("Cache-Control", "no-store");

  server.streamFile(file, "text/plain");

  file.close();
}

// =====================================================
// 14. TABEL RIWAYAT
// =====================================================

void handleData() {

  if (!filesystemSiap) {

    server.send(
      500,
      "text/plain",
      "LittleFS tidak tersedia"
    );

    return;
  }

  File file = LittleFS.open(FILE_CSV, "r");

  if (!file) {

    server.send(
      500,
      "text/plain",
      "File tidak ditemukan"
    );

    return;
  }

  String html = "";

  file.readStringUntil('\n');

  while (file.available()) {

    String baris = file.readStringUntil('\n');

    baris.trim();

    if (baris.length() == 0) {
      continue;
    }

    int p1 = baris.indexOf(',');
    int p2 = baris.indexOf(',', p1 + 1);
    int p3 = baris.indexOf(',', p2 + 1);
    int p4 = baris.indexOf(',', p3 + 1);

    if (p1 < 0 || p2 < 0 || p3 < 0 || p4 < 0) {
      continue;
    }

    String no = baris.substring(0, p1);
    String fase = baris.substring(p1 + 1, p2);
    String waktu = baris.substring(p2 + 1, p3);
    String arus = baris.substring(p3 + 1, p4);
    String jarak = baris.substring(p4 + 1);

    html += "<tr>";

    html += "<td>" + no + "</td>";
    html += "<td>" + fase + "</td>";
    html += "<td>" + waktu + "</td>";
    html += "<td>" + arus + "</td>";
    html += "<td>" + jarak + "</td>";

    html += "</tr>";
  }

  file.close();

  if (html.length() == 0) {
    html = "<tr><td colspan='5'>Belum ada data</td></tr>";
  }

  server.send(200, "text/html", html);
}

// =====================================================
// 15. SIMPAN DATA MULTIMETER
// =====================================================

void handleSave() {

  if (!filesystemSiap) {

    server.send(
      500,
      "text/plain",
      "LittleFS tidak tersedia"
    );

    return;
  }

  if (!server.hasArg("fase") ||
      !server.hasArg("arus")) {

    server.send(
      400,
      "text/plain",
      "Data tidak lengkap"
    );

    return;
  }

  String fase = server.arg("fase");
  String arusText = server.arg("arus");

  if (fase != "Active" &&
      fase != "Light-Sleep" &&
      fase != "Deep-Sleep") {

    server.send(
      400,
      "text/plain",
      "Fase tidak valid"
    );

    return;
  }

  if (arusText.length() == 0) {

    server.send(
      400,
      "text/plain",
      "Arus belum diisi"
    );

    return;
  }

  float arus = arusText.toFloat();

  if (arus < 0) {

    server.send(
      400,
      "text/plain",
      "Arus tidak valid"
    );

    return;
  }

  int nomor = hitungData() + 1;

  String waktu =
    String(millis() / 1000) + " detik";

  String jarak = "-";

  if (fase == "Active" && jarakTerakhir >= 0) {
    jarak = String(jarakTerakhir, 2);
  }

  File file = LittleFS.open(FILE_CSV, "a");

  if (!file) {

    server.send(
      500,
      "text/plain",
      "Gagal membuka file CSV"
    );

    return;
  }

  file.print(nomor);
  file.print(",");

  file.print(fase);
  file.print(",");

  file.print(waktu);
  file.print(",");

  file.print(arus, 3);
  file.print(",");

  file.println(jarak);

  file.close();

  tambahLog(
    "Data multimeter tersimpan. Fase: " +
    fase +
    ", arus: " +
    String(arus, 3) +
    " mA"
  );

  server.send(
    200,
    "text/plain",
    "Data berhasil disimpan!"
  );
}

// =====================================================
// 16. DOWNLOAD CSV
// =====================================================

void handleDownload() {

  if (!filesystemSiap) {

    server.send(
      500,
      "text/plain",
      "LittleFS tidak tersedia"
    );

    return;
  }

  File file = LittleFS.open(FILE_CSV, "r");

  if (!file) {

    server.send(
      404,
      "text/plain",
      "File tidak ditemukan"
    );

    return;
  }

  server.sendHeader(
    "Content-Disposition",
    "attachment; filename=riwayat_pengukuran.csv"
  );

  server.streamFile(file, "text/csv");

  file.close();
}

// =====================================================
// 17. HAPUS RIWAYAT
// =====================================================

void handleClear() {

  if (filesystemSiap) {

    LittleFS.remove(FILE_CSV);

    siapkanFile();

    tambahLog("Seluruh riwayat CSV dihapus.");

  }

  server.sendHeader("Location", "/");

  server.send(303);
}

// =====================================================
// 18. WIFI ACCESS POINT
// =====================================================

void mulaiAccessPoint() {

  WiFi.mode(WIFI_OFF);

  delay(300);

  WiFi.mode(WIFI_AP);

  delay(300);

  bool berhasil = WiFi.softAP(
    AP_SSID,
    AP_PASSWORD,
    6,
    false,
    4
  );

  if (!berhasil) {

    tambahLog("Gagal membuat Access Point. Mencoba ulang.");

    delay(1000);

    berhasil = WiFi.softAP(
      AP_SSID,
      AP_PASSWORD
    );

  }

  if (berhasil) {

    tambahLog("================================");
    tambahLog("WIFI ACCESS POINT AKTIF");
    tambahLog("SSID: " + String(AP_SSID));
    tambahLog("Password: " + String(AP_PASSWORD));
    tambahLog("IP: " + WiFi.softAPIP().toString());
    tambahLog("================================");

  } else {

    tambahLog("ACCESS POINT GAGAL DIAKTIFKAN.");

  }
}

// =====================================================
// 19. MEMULAI ACTIVE
// =====================================================

void mulaiActive(bool otomatis) {

  if (activeRunning ||
      pendingLightSleep ||
      pendingDeepSleep) {

    tambahLog("Perintah ditolak: fase lain masih berjalan.");

    return;
  }

  autoStage = otomatis ? 1 : 0;

  strcpy(faseTerakhir, "Active");

  totalJarak = 0;

  jarakTerakhir = -1;
  jarakRataRata = -1;

  jumlahPembacaan = 0;

  waktuMulaiActive = millis();

  waktuSensorTerakhir = 0;
  waktuLogTerakhir = 0;

  activeRunning = true;

  kedipLED(1);

  digitalWrite(LED_PIN, LOW);

  tambahLog("================================");
  tambahLog("MEMULAI FASE ACTIVE");
  tambahLog("Durasi: " + String(DURASI_ACTIVE / 1000) + " detik");
  tambahLog("Pembacaan sensor HC-SR04 dimulai.");
  tambahLog("================================");
}

// =====================================================
// 20. PROSES ACTIVE TANPA MEMBLOKIR WEB SERVER
// =====================================================

void prosesActive() {

  if (!activeRunning) {
    return;
  }

  unsigned long sekarang = millis();

  // Pembacaan sensor
  if (sekarang - waktuSensorTerakhir >= INTERVAL_SENSOR) {

    waktuSensorTerakhir = sekarang;

    float jarak = ukurJarak();

    if (jarak > 0) {

      jarakTerakhir = jarak;

      // Hitung tinggi dan persentase air di cup
      float tinggiMaks = JARAK_CUP_KOSONG_CM - JARAK_CUP_PENUH_CM;
      tinggiAirCm = JARAK_CUP_KOSONG_CM - jarak;
      if (tinggiAirCm < 0) tinggiAirCm = 0;
      if (tinggiAirCm > tinggiMaks) tinggiAirCm = tinggiMaks;
      persenAir = (tinggiAirCm / tinggiMaks) * 100.0;

      totalJarak += jarak;

      jumlahPembacaan++;

    }
  }

  // Log jarak setiap satu detik
  if (sekarang - waktuLogTerakhir >= INTERVAL_LOG) {

    waktuLogTerakhir = sekarang;

    if (jarakTerakhir >= 0) {

      tambahLog(
        "Active | Jarak: " +
        String(jarakTerakhir, 2) +
        " cm | Pembacaan: " +
        String(jumlahPembacaan)
      );

    } else {

      tambahLog(
        "Active | Sensor belum menerima pantulan."
      );

    }
  }

  // Cek durasi
  if (sekarang - waktuMulaiActive >= DURASI_ACTIVE) {

    activeRunning = false;

    if (jumlahPembacaan > 0) {

      jarakRataRata =
        totalJarak / jumlahPembacaan;

    }

    strcpy(faseTerakhir, "Active selesai");

    tambahLog("================================");
    tambahLog("FASE ACTIVE SELESAI");
    tambahLog("Jumlah pembacaan: " + String(jumlahPembacaan));
    tambahLog("Jarak terakhir: " + String(jarakTerakhir, 2) + " cm");
    tambahLog("Rata-rata jarak: " + String(jarakRataRata, 2) + " cm");
    tambahLog("================================");

    // Jika mode otomatis, lanjut ke Light-Sleep
    if (autoStage == 1) {

      autoStage = 2;

      pendingLightSleep = true;

      tambahLog("Mode otomatis: lanjut ke Light-Sleep.");

    }

  }
}

// =====================================================
// 21. MEMULAI LIGHT-SLEEP
// =====================================================

void mulaiLightSleep() {

  pendingLightSleep = false;

  if (activeRunning) {
    return;
  }

  strcpy(faseTerakhir, "Light-Sleep");

  tambahLog("================================");
  tambahLog("MEMULAI FASE LIGHT-SLEEP");
  tambahLog("Durasi: " + String(DURASI_LIGHT_SLEEP / 1000) + " detik");
  tambahLog("WiFi akan dimatikan sementara.");
  tambahLog("================================");

  kedipLED(2);

  digitalWrite(LED_PIN, LOW);

  WiFi.mode(WIFI_OFF);

  delay(300);

  esp_sleep_enable_timer_wakeup(
    DURASI_LIGHT_SLEEP * 1000ULL
  );

  esp_light_sleep_start();

  // Program melanjutkan dari sini setelah bangun
  strcpy(faseTerakhir, "Light-Sleep selesai");

  tambahLog("ESP32 bangun dari Light-Sleep.");

  mulaiAccessPoint();

  // Jika mode otomatis, lanjutkan ke Deep-Sleep setelah Light-Sleep.
  if (autoStage == 2) {
    pendingDeepSleep = true;
    tambahLog("Mode otomatis: lanjut ke Deep-Sleep.");
  }
}

// =====================================================
// 22. MEMULAI DEEP-SLEEP
// =====================================================

void mulaiDeepSleep() {

  pendingDeepSleep = false;

  if (activeRunning) {
    return;
  }

  strcpy(faseTerakhir, "Deep-Sleep");

  tambahLog("================================");
  tambahLog("MEMULAI FASE DEEP-SLEEP");
  tambahLog("Durasi: " + String(DURASI_DEEP_SLEEP / 1000000ULL) + " detik");
  tambahLog("ESP32 akan restart setelah bangun.");
  tambahLog("================================");

  kedipLED(3);

  digitalWrite(LED_PIN, LOW);

  WiFi.mode(WIFI_OFF);

  delay(300);

  // Jika mode otomatis, tandai bahwa setelah bangun selesai
  if (autoStage == 2) {
    autoStage = 3;
  }

  Serial.flush();

  esp_sleep_enable_timer_wakeup(
    DURASI_DEEP_SLEEP
  );

  esp_deep_sleep_start();
}

// =====================================================
// 23. TOMBOL MODE MANUAL DAN OTOMATIS
// =====================================================

void handleRun() {

  if (!server.hasArg("mode")) {

    server.send(
      400,
      "text/plain",
      "Mode tidak ditemukan."
    );

    return;
  }

  String mode = server.arg("mode");

  if (activeRunning ||
      pendingLightSleep ||
      pendingDeepSleep) {

    server.send(
      409,
      "text/plain",
      "Fase lain masih berjalan. Tunggu sampai selesai."
    );

    return;
  }

  if (mode == "active") {

    server.send(
      200,
      "text/plain",
      "Active dimulai. Lihat panel Log Serial dan data jarak."
    );

    mulaiActive(false);

  }

  else if (mode == "light") {

    server.send(
      200,
      "text/plain",
      "Light-Sleep akan dimulai. Wi-Fi terputus sementara."
    );

    pendingLightSleep = true;

  }

  else if (mode == "deep") {

    server.send(
      200,
      "text/plain",
      "Deep-Sleep akan dimulai. ESP32 akan bangun otomatis."
    );

    pendingDeepSleep = true;

  }

  else if (mode == "auto") {

    server.send(
      200,
      "text/plain",
      "Mode otomatis dimulai. Urutan Active, Light-Sleep, Deep-Sleep."
    );

    mulaiActive(true);

  }

  else {

    server.send(
      400,
      "text/plain",
      "Mode tidak valid."
    );

  }
}

// =====================================================
// 24. RESTART ESP32
// =====================================================

void handleRestart() {

  server.send(
    200,
    "text/plain",
    "ESP32 sedang direstart."
  );

  delay(500);

  esp_restart();
}

// =====================================================
// 25. DAFTAR ROUTE WEB SERVER
// =====================================================

void aturRoute() {

  server.on("/", HTTP_GET, []() {

    server.send(
      200,
      "text/html",
      halamanWeb()
    );

  });

  server.on("/status", HTTP_GET, handleStatus);

  server.on("/logs", HTTP_GET, handleLogs);

  server.on("/data", HTTP_GET, handleData);

  server.on("/save", HTTP_POST, handleSave);

  server.on("/download", HTTP_GET, handleDownload);

  server.on("/clear", HTTP_GET, handleClear);

  server.on("/run", HTTP_GET, handleRun);

  server.on("/restart", HTTP_GET, handleRestart);

}

// =====================================================
// 26. SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();

  Serial.println("================================");
  Serial.println(" ESP32 MONITORING PENGUKURAN");
  Serial.println("================================");

  pinMode(TRIG_PIN, OUTPUT);

  pinMode(ECHO_PIN, INPUT);

  pinMode(LED_PIN, OUTPUT);

  digitalWrite(TRIG_PIN, LOW);

  digitalWrite(LED_PIN, LOW);

  // -------------------------------------------------
  // LittleFS
  // -------------------------------------------------

  Serial.println("Memulai LittleFS...");

  // true = format otomatis jika gagal mount.
  // Jika diformat, riwayat CSV dan log lama akan hilang.
  filesystemSiap = LittleFS.begin(true);

  if (filesystemSiap) {

    Serial.println("LittleFS berhasil diinisialisasi.");

    siapkanFile();

  } else {

    Serial.println("LittleFS GAGAL diinisialisasi.");

  }

  // -------------------------------------------------
  // Penyebab ESP32 menyala
  // -------------------------------------------------

  esp_sleep_wakeup_cause_t penyebab =
    esp_sleep_get_wakeup_cause();

  if (penyebab == ESP_SLEEP_WAKEUP_TIMER) {

    strcpy(faseTerakhir, "Deep-Sleep selesai");

    tambahLog("ESP32 bangun dari Deep-Sleep.");

    if (autoStage == 2) {

      tambahLog("Mode otomatis: melanjutkan ke Deep-Sleep.");

      pendingDeepSleep = true;

    }

    else if (autoStage == 3) {

      autoStage = 0;

      tambahLog("MODE OTOMATIS SELESAI.");

    }

  } else {

    strcpy(faseTerakhir, "Siap");

    autoStage = 0;

    tambahLog("ESP32 dinyalakan.");

  }

  // -------------------------------------------------
  // Web Server
  // -------------------------------------------------

  aturRoute();

  mulaiAccessPoint();

  server.begin();

  serverAktif = true;

  tambahLog("Web Server berhasil dimulai.");

  tambahLog("ESP32 siap digunakan.");

}

// =====================================================
// 27. LOOP
// =====================================================

void loop() {

  // Layani permintaan browser terus-menerus
  if (serverAktif) {

    server.handleClient();

  }

  // Proses Active secara bertahap
  prosesActive();

  // Jika Active selesai pada mode otomatis,
  // mulai Light-Sleep
  if (pendingLightSleep && !activeRunning) {

    mulaiLightSleep();

  }

  // Jalankan Deep-Sleep jika diminta
  if (pendingDeepSleep && !activeRunning) {

    mulaiDeepSleep();

  }

  delay(2);

}
