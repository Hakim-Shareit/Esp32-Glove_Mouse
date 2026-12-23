# Glove Mouse ESP32 (Sarung Tangan Mouse)

> ⚠️ **Status: masih dalam pengembangan (belum selesai).**
> Alat sudah berjalan, tetapi masih ada masalah yang belum ditemukan solusinya. Kode terbaru dan solusinya akan diperbarui di repositori GitHub ini.

Sarung tangan yang berfungsi sebagai mouse Bluetooth. Kursor digerakkan dengan gerakan tangan (sensor MPU6050), klik memakai tombol di jari telunjuk. Posisi genggamnya seperti memegang vertical mouse.

Tombol makro yang bisa dikustomisasi direncanakan, tetapi belum dibahas pada versi ini. Fokus saat ini fungsi mouse.

## Komponen

- ESP32 DevKit V1 (DOIT) dan ESP32 expansion board
- Sensor MPU6050
- Baterai 18650 dan battery shield (keluaran 5 V, cas via micro USB)
- 3 tombol kecil dan 1 saklar besar
- Kabel, kabel USB Type-C, kabel micro USB, sarung tangan kain

Estimasi biaya sekitar Rp 206.000, belum termasuk box atau wadah ESP32 dan baterai.

## Sambungan Pin

| Komponen | ESP32 |
|---|---|
| MPU6050 VCC / GND | 3V3 / GND |
| MPU6050 SCL / SDA | GPIO 22 / GPIO 21 |
| Klik kiri (telunjuk, ruas tengah) | GPIO 25 ke GND |
| Klik kanan (telunjuk, ruas pangkal) | GPIO 26 ke GND |
| Jeda kursor (telunjuk, ruas ujung) | GPIO 27 ke GND |
| Battery shield 5V (lewat saklar) / GND | VIN / GND |

## Software

- Arduino IDE 2.3.11
- Board `esp32` by Espressif Systems 3.3.13
- NimBLE-Arduino 2.6.0
- `Wire` (bawaan)

## Cara Menggunakan

1. Buka file `.ino` di Arduino IDE.
2. Matikan saklar baterai, sambungkan ESP32 dengan kabel Type-C.
3. Pilih board **DOIT ESP32 DEVKIT V1** dan port, lalu **Upload**.
4. Cabut kabel, pakai sarung tangan, lalu nyalakan saklar.
5. Diamkan tangan saat kalibrasi.
6. Pairing lewat menu Bluetooth di komputer.

Jika kursor tidak bergerak, lupakan (*Forget*) perangkat lalu pairing ulang.

## Hasil Pengujian Sementara

Diuji dengan Bluetooth 5.0 dan 5.1.

- Gerakan kursor dan klik berfungsi.
- Jangkauan responsif maksimal 3 meter.
- Daya tahan baterai maksimal 3 jam.

## Masalah yang Belum Terselesaikan

| Masalah | Status |
|---|---|
| Setelah dinyalakan ulang, perangkat harus dilupakan lalu di-pairing lagi | Solusi belum ditemukan |
| Sesekali delay sekitar 0,25 detik | Solusi belum ditemukan |
| Pada jarak 5 meter, delay hingga 2 detik | Solusi belum ditemukan |
| Gerakan atas–bawah jauh lebih sensitif daripada kiri–kanan | Solusi belum ditemukan |
| Belum ada mode idle untuk mematikan sensor otomatis | Belum dibuat |

## Rencana Pengembangan

- [ ] Sambung ulang otomatis
- [ ] Mengurangi latensi
- [ ] Menyeimbangkan sensitivitas sumbu
- [ ] Mode idle hemat daya
- [ ] Tombol makro yang bisa dikustomisasi
- [ ] Box/wadah dan PCB yang lebih ringkas

## Referensi

1. https://jurnal.usk.ac.id/JRE/article/view/25816/18_3_1_135_143
2. https://ojs.amiklps.ac.id/index.php/home/article/view/312/209

## Pembuat

Hakim Syarifuddin (24063005) – Tugas mata kuliah Internet of Things
