# Game Snake Mini — ESP32 + TFT ST7735 + Joystick KY-023

Game Snake klasik di layar kecil, dimainkan dengan joystick. Dorong stik
ke arah yang dituju, makan kotak merah untuk menambah skor. Setiap makanan
membuat ular makin panjang dan makin cepat. Menabrak dinding atau ekor
sendiri berarti game over — tekan tombol joystick untuk main lagi.

Video penjelasan (60 detik):
https://youtube.com/shorts/0lu1F-o5ia4

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak permainan |
| TFT ST7735 128x160 | Layar arena + skor (SPI) |
| Joystick KY-023 | 2 sumbu analog (VRx, VRy) + tombol tekan (SW) |
| Catu USB 5V | Dicatu dari charger / laptop lewat USB ESP32 |

## Wiring

| Dari | Ke |
|---|---|
| TFT SCK | ESP32 GPIO18 |
| TFT MOSI | ESP32 GPIO23 |
| TFT CS | ESP32 GPIO5 |
| TFT DC | ESP32 GPIO2 |
| TFT RST | ESP32 GPIO4 |
| TFT VCC | ESP32 3V3 |
| TFT GND | GND |
| Joystick VRx | ESP32 GPIO34 |
| Joystick VRy | ESP32 GPIO35 |
| Joystick SW | ESP32 GPIO25 |
| Joystick VCC | ESP32 3V3 |
| Joystick GND | GND |

Skema lengkap: [schematic.png](schematic.png)

Perhatian daya: TFT ST7735 dan joystick dicatu dari pin 3V3 ESP32.
Jangan beri 5V ke pin VCC TFT — modul ini bekerja di 3,3 volt.
ESP32 sendiri dicatu lewat USB 5V.

## Cara kerja

Arena dibagi jadi kotak-kotak 8x8 piksel: 16 kolom x 18 baris, dengan
bar skor di bagian atas layar. Ular mulai dengan panjang 3 kotak di
tengah arena dan bergerak sendiri satu kotak tiap langkah.

| Masukan | Reaksi |
|---|---|
| Joystick didorong | Ular belok ke arah dorongan (putar balik 180 derajat ditolak) |
| Ular makan kotak merah | Skor +1, ular tambah 1 ruas, langkah makin cepat |
| Ular menabrak dinding / ekor | Game over, skor akhir tampil di layar |
| Tombol joystick ditekan | Mulai permainan / main lagi setelah game over |

Kecepatan awal satu langkah tiap 180 milidetik. Setiap makanan yang
dimakan memangkas jeda 8 milidetik, sampai batas tercepat 70 milidetik.
Joystick dibaca tiap loop dengan zona mati ±700 dari nilai tengah ADC
(2048) supaya ular tidak bergerak sendiri saat stik dilepas.

## Konfigurasi

Semua pengaturan ada di bagian atas sketch
`GameSnakeMiniTFTST7735/GameSnakeMiniTFTST7735.ino`:

| Konstanta | Nilai | Arti |
|---|---|---|
| `JEDA_AWAL_MS` | 180 | Jeda antar langkah di awal permainan |
| `JEDA_MINIMUM_MS` | 70 | Jeda tercepat (batas kecepatan) |
| `PERCEPAT_PER_MAKAN_MS` | 8 | Percepatan tiap kali makan |
| `ZONA_MATI` | 700 | Zona mati joystick (dari nilai tengah 2048) |
| `UKURAN_KOTAK` | 8 | Ukuran satu kotak arena (piksel) |

Catatan arah joystick: dorong stik ke atas membuat nilai VRy mengecil.
Kalau arah atas-bawah terasa terbalik di modul joystick Anda, tukar
cabang `ARAH_ATAS` dan `ARAH_BAWAH` di fungsi `bacaArahJoystick()`.

## Compile terverifikasi

- Board: ESP32 DevKit (`esp32:esp32:esp32`), ESP32 core 4.0.0
- Sketch memakai 337.260 byte (25%) dari flash, RAM 25.652 byte (7%)
- Library: Adafruit ST7735 and ST7789 1.12.0, Adafruit GFX 2.0.0,
  Adafruit BusIO (lihat folder `libraries/`)

## Library

Pasang library di folder `libraries/` lewat Arduino IDE
(Sketch > Include Library > Add .ZIP Library) atau salin foldernya
ke folder libraries Arduino Anda:

- `Adafruit_ST7735_and_ST7789_Library.zip`
- `Adafruit_GFX_Library.zip`
- `Adafruit_BusIO.zip`
