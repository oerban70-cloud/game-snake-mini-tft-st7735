/*
 * Video YouTube (Short): https://youtube.com/shorts/0lu1F-o5ia4
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */

/*
 * Game Snake Mini — ESP32 + TFT ST7735 128x160 + Joystick KY-023
 *
 * Ular dikendalikan dengan joystick: dorong stik ke arah yang dituju,
 * makan kotak merah untuk menambah skor. Setiap makanan membuat ular
 * makin panjang dan makin cepat. Menabrak dinding atau ekor sendiri
 * berarti game over — tekan tombol joystick untuk main lagi.
 *
 * Wiring (lihat schematic.png):
 *   TFT ST7735 SCK  -> GPIO18   (SPI hardware)
 *   TFT ST7735 MOSI -> GPIO23   (SPI hardware)
 *   TFT ST7735 CS   -> GPIO5
 *   TFT ST7735 DC   -> GPIO2
 *   TFT ST7735 RST  -> GPIO4
 *   TFT ST7735 VCC  -> 3V3, GND -> GND
 *   Joystick VRx    -> GPIO34   (ADC, hanya input)
 *   Joystick VRy    -> GPIO35   (ADC, hanya input)
 *   Joystick SW     -> GPIO25   (tombol, aktif LOW, pull-up internal)
 *   Joystick VCC    -> 3V3, GND -> GND
 *
 * Library yang dibutuhkan (sertakan di folder libraries/):
 *   Adafruit ST7735 and ST7789 Library (diuji 1.12.0)
 *   Adafruit GFX Library (diuji 2.0.0)
 *   Adafruit BusIO (dependensi ST7735)
 *
 * Board: ESP32 DevKit (esp32:esp32:esp32), ESP32 core 4.0.0
 * Terverifikasi compile: lihat README.md untuk angka flash/RAM.
 */

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// ---------- Pin TFT ST7735 (SPI hardware VSPI ESP32) ----------
const uint8_t PIN_TFT_CS   = 5;   // Chip Select layar
const uint8_t PIN_TFT_DC   = 2;   // Data/Command layar
const uint8_t PIN_TFT_RST  = 4;   // Reset layar
const uint8_t PIN_TFT_MOSI = 23;  // Data SPI (hardware)
const uint8_t PIN_TFT_SCK  = 18;  // Clock SPI (hardware)

// ---------- Pin joystick KY-023 ----------
const uint8_t PIN_JOY_X  = 34;  // Sumbu X (ADC, hanya input)
const uint8_t PIN_JOY_Y  = 35;  // Sumbu Y (ADC, hanya input)
const uint8_t PIN_JOY_SW = 25;  // Tombol tekan (aktif LOW)

// ---------- Geometri arena ----------
// Layar 128x160. Bar skor 16 px di atas, arena 128x144 di bawahnya.
// Satu kotak arena = 8x8 px -> 16 kolom x 18 baris.
const uint8_t LEBAR_LAYAR   = 128;
const uint8_t TINGGI_LAYAR  = 160;
const uint8_t TINGGI_BAR_SKOR = 16;
const uint8_t UKURAN_KOTAK  = 8;
const uint8_t JUMLAH_KOLOM  = LEBAR_LAYAR / UKURAN_KOTAK;              // 16
const uint8_t JUMLAH_BARIS  = (TINGGI_LAYAR - TINGGI_BAR_SKOR)
                              / UKURAN_KOTAK;                          // 18
const uint16_t MAKS_PANJANG_ULAR = JUMLAH_KOLOM * JUMLAH_BARIS;         // 288

// ---------- Warna ----------
const uint16_t WARNA_LATAR  = ST7735_BLACK;
const uint16_t WARNA_ULAR   = ST7735_GREEN;
const uint16_t WARNA_KEPALA = ST7735_YELLOW;
const uint16_t WARNA_MAKANAN = ST7735_RED;
const uint16_t WARNA_TEKS   = ST7735_WHITE;
const uint16_t WARNA_BINGKAI = ST7735_WHITE;

// ---------- Joystick ----------
const int NILAI_TENGAH_ADC = 2048;  // ADC 12-bit ESP32: 0..4095
const int ZONA_MATI        = 700;   // Dorongan di bawah ini diabaikan
const unsigned long DEBOUNCE_TOMBOL_MS = 200;

// ---------- Kecepatan ----------
// Jeda antar langkah ular. Makin kecil = makin cepat.
const unsigned long JEDA_AWAL_MS      = 180;
const unsigned long JEDA_MINIMUM_MS   = 70;
const unsigned long PERCEPAT_PER_MAKAN_MS = 8;

// ---------- Arah gerak ----------
enum Arah { ARAH_KANAN, ARAH_KIRI, ARAH_ATAS, ARAH_BAWAH };

// ---------- Status permainan ----------
enum StatusGame { STATUS_DIAM, STATUS_MAIN, STATUS_KALAH };

Adafruit_ST7735 tft = Adafruit_ST7735(PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);

uint8_t ularX[MAKS_PANJANG_ULAR];  // Kolom tiap ruas ular (kepala = indeks 0)
uint8_t ularY[MAKS_PANJANG_ULAR];  // Baris tiap ruas ular
uint16_t panjangUlar = 3;
uint8_t makananX = 0;
uint8_t makananY = 0;
uint16_t skor = 0;
Arah arahGerak = ARAH_KANAN;
StatusGame statusGame = STATUS_DIAM;
unsigned long jedaLangkahMs = JEDA_AWAL_MS;
unsigned long waktuLangkahTerakhirMs = 0;
unsigned long waktuTombolTerakhirMs = 0;

// ---------- Gambar ----------

// Gambar satu kotak arena pada posisi kolom/baris tertentu.
void gambarKotak(uint8_t kolom, uint8_t baris, uint16_t warna) {
  tft.fillRect(kolom * UKURAN_KOTAK,
               TINGGI_BAR_SKOR + baris * UKURAN_KOTAK,
               UKURAN_KOTAK, UKURAN_KOTAK, warna);
}

// Tulis skor di bar atas (hapus dulu isi bar lama supaya tidak menumpuk).
void tampilkanSkor() {
  tft.fillRect(0, 0, LEBAR_LAYAR, TINGGI_BAR_SKOR, WARNA_LATAR);
  tft.setTextColor(WARNA_TEKS);
  tft.setTextSize(2);
  tft.setCursor(4, 1);
  tft.print("SKOR:");
  tft.print(skor);
}

// Gambar bingkai arena + ular + makanan dari awal.
void gambarArenaPenuh() {
  tft.fillScreen(WARNA_LATAR);
  tft.drawRect(0, TINGGI_BAR_SKOR, LEBAR_LAYAR,
               TINGGI_LAYAR - TINGGI_BAR_SKOR, WARNA_BINGKAI);
  tampilkanSkor();
  gambarKotak(makananX, makananY, WARNA_MAKANAN);
  for (uint16_t i = 0; i < panjangUlar; i++) {
    gambarKotak(ularX[i], ularY[i],
                i == 0 ? WARNA_KEPALA : WARNA_ULAR);
  }
}

// Layar awal: judul + cara main.
void tampilkanLayarAwal() {
  tft.fillScreen(WARNA_LATAR);
  tft.setTextColor(WARNA_KEPALA);
  tft.setTextSize(3);
  tft.setCursor(22, 30);
  tft.println("SNAKE");
  tft.setTextColor(WARNA_TEKS);
  tft.setTextSize(1);
  tft.setCursor(14, 70);
  tft.println("Joystick: arahkan");
  tft.setCursor(14, 84);
  tft.println("ular ke makanan.");
  tft.setCursor(14, 108);
  tft.println("Jangan tabrak");
  tft.setCursor(14, 122);
  tft.println("dinding / ekor!");
  tft.setTextColor(WARNA_MAKANAN);
  tft.setTextSize(1);
  tft.setCursor(28, 146);
  tft.println("TEKAN TOMBOL");
}

// Layar kalah: skor akhir + cara main lagi.
void tampilkanLayarKalah() {
  tft.fillScreen(WARNA_LATAR);
  tft.setTextColor(WARNA_MAKANAN);
  tft.setTextSize(2);
  tft.setCursor(14, 40);
  tft.println("GAME OVER");
  tft.setTextColor(WARNA_TEKS);
  tft.setTextSize(2);
  tft.setCursor(10, 80);
  tft.print("SKOR: ");
  tft.println(skor);
  tft.setTextSize(1);
  tft.setCursor(14, 120);
  tft.println("Tekan tombol untuk");
  tft.setCursor(14, 134);
  tft.println("main lagi.");
}

// ---------- Logika permainan ----------

// Cek apakah satu sel arena sedang ditempati badan ular.
bool selDitempatiUlar(uint8_t kolom, uint8_t baris) {
  for (uint16_t i = 0; i < panjangUlar; i++) {
    if (ularX[i] == kolom && ularY[i] == baris) {
      return true;
    }
  }
  return false;
}

// Letakkan makanan di sel acak yang kosong (bukan di badan ular).
// Kalau papan sudah penuh (ular menang), makanan disembunyikan
// di luar arena supaya loop acak tidak jalan selamanya.
void letakkanMakananAcak() {
  if (panjangUlar >= MAKS_PANJANG_ULAR) {
    makananX = 255;
    makananY = 255;
    return;
  }
  do {
    makananX = random(JUMLAH_KOLOM);
    makananY = random(JUMLAH_BARIS);
  } while (selDitempatiUlar(makananX, makananY));
}

// Kembalikan ular ke posisi awal di tengah arena.
void resetPermainan() {
  panjangUlar = 3;
  uint8_t kolomTengah = JUMLAH_KOLOM / 2;
  uint8_t barisTengah = JUMLAH_BARIS / 2;
  for (uint16_t i = 0; i < panjangUlar; i++) {
    ularX[i] = kolomTengah - i;
    ularY[i] = barisTengah;
  }
  arahGerak = ARAH_KANAN;
  skor = 0;
  jedaLangkahMs = JEDA_AWAL_MS;
  waktuLangkahTerakhirMs = millis();
  letakkanMakananAcak();
  gambarArenaPenuh();
}

// Baca joystick, ubah arah bila stik didorong jelas ke satu sisi.
// Arah berlawanan (putar balik 180 derajat) ditolak supaya ular
// tidak langsung menabrak lehernya sendiri.
void bacaArahJoystick() {
  int nilaiX = analogRead(PIN_JOY_X);
  int nilaiY = analogRead(PIN_JOY_Y);
  int selisihX = nilaiX - NILAI_TENGAH_ADC;
  int selisihY = nilaiY - NILAI_TENGAH_ADC;

  // Sumbu yang dorongannya paling jauh yang menang.
  if (abs(selisihX) > abs(selisihY) && abs(selisihX) > ZONA_MATI) {
    if (selisihX > 0 && arahGerak != ARAH_KIRI) {
      arahGerak = ARAH_KANAN;
    } else if (selisihX < 0 && arahGerak != ARAH_KANAN) {
      arahGerak = ARAH_KIRI;
    }
  } else if (abs(selisihY) > ZONA_MATI) {
    // Dorong stik ke atas membuat nilai VRy mengecil.
    if (selisihY < 0 && arahGerak != ARAH_BAWAH) {
      arahGerak = ARAH_ATAS;
    } else if (selisihY > 0 && arahGerak != ARAH_ATAS) {
      arahGerak = ARAH_BAWAH;
    }
  }
}

// Geser ular satu kotak ke arah gerak. Mengembalikan false bila menabrak
// dinding atau badan sendiri (game over).
bool majukanUlar() {
  uint8_t kepalaX = ularX[0];
  uint8_t kepalaY = ularY[0];
  int8_t kepalaBaruX = kepalaX;
  int8_t kepalaBaruY = kepalaY;

  switch (arahGerak) {
    case ARAH_KANAN: kepalaBaruX++; break;
    case ARAH_KIRI:  kepalaBaruX--; break;
    case ARAH_ATAS:  kepalaBaruY--; break;
    case ARAH_BAWAH: kepalaBaruY++; break;
  }

  // Menabrak dinding arena.
  if (kepalaBaruX < 0 || kepalaBaruX >= JUMLAH_KOLOM ||
      kepalaBaruY < 0 || kepalaBaruY >= JUMLAH_BARIS) {
    return false;
  }

  bool makan = (kepalaBaruX == makananX && kepalaBaruY == makananY);

  // Menabrak badan sendiri. Ekor paling ujung boleh dilewati karena
  // ekor itu bergerak maju di langkah yang sama (kecuali saat makan,
  // karena ekor tidak bergerak).
  uint16_t batasCek = makan ? panjangUlar : panjangUlar - 1;
  for (uint16_t i = 0; i < batasCek; i++) {
    if (ularX[i] == kepalaBaruX && ularY[i] == kepalaBaruY) {
      return false;
    }
  }

  // Hapus ekor lama dari layar bila tidak makan.
  if (!makan) {
    gambarKotak(ularX[panjangUlar - 1], ularY[panjangUlar - 1], WARNA_LATAR);
  }

  // Geser semua ruas satu posisi ke belakang.
  for (uint16_t i = panjangUlar; i > 0; i--) {
    ularX[i] = ularX[i - 1];
    ularY[i] = ularY[i - 1];
  }
  ularX[0] = kepalaBaruX;
  ularY[0] = kepalaBaruY;

  if (makan) {
    if (panjangUlar < MAKS_PANJANG_ULAR) {
      panjangUlar++;
    }
    skor++;
    tampilkanSkor();
    // Makin banyak makan, makin cepat — sampai batas minimum.
    if (jedaLangkahMs > JEDA_MINIMUM_MS + PERCEPAT_PER_MAKAN_MS) {
      jedaLangkahMs -= PERCEPAT_PER_MAKAN_MS;
    } else {
      jedaLangkahMs = JEDA_MINIMUM_MS;
    }
    letakkanMakananAcak();
    gambarKotak(makananX, makananY, WARNA_MAKANAN);
  }

  // Gambar ulang kepala (kuning) dan bekas kepala yang kini jadi badan.
  gambarKotak(ularX[0], ularY[0], WARNA_KEPALA);
  gambarKotak(ularX[1], ularY[1], WARNA_ULAR);
  return true;
}

// Tombol joystick ditekan (aktif LOW) dengan debounce sederhana.
bool tombolDitekan() {
  if (digitalRead(PIN_JOY_SW) == LOW &&
      millis() - waktuTombolTerakhirMs > DEBOUNCE_TOMBOL_MS) {
    waktuTombolTerakhirMs = millis();
    return true;
  }
  return false;
}

// ---------- Setup & loop ----------

void setup() {
  Serial.begin(115200);
  pinMode(PIN_JOY_X, INPUT);
  pinMode(PIN_JOY_Y, INPUT);
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
  randomSeed(analogRead(PIN_JOY_X) ^ micros());

  tft.initR(INITR_BLACKTAB);  // Tab hitam = ST7735 128x160
  tft.setRotation(0);
  tampilkanLayarAwal();
  Serial.println("Game Snake siap. Tekan tombol joystick untuk mulai.");
}

void loop() {
  if (statusGame == STATUS_DIAM) {
    if (tombolDitekan()) {
      statusGame = STATUS_MAIN;
      resetPermainan();
    }
    return;
  }

  if (statusGame == STATUS_KALAH) {
    if (tombolDitekan()) {
      statusGame = STATUS_MAIN;
      resetPermainan();
    }
    return;
  }

  // Sedang main: baca arah tiap loop, geser ular sesuai jeda langkah.
  bacaArahJoystick();
  if (millis() - waktuLangkahTerakhirMs >= jedaLangkahMs) {
    waktuLangkahTerakhirMs = millis();
    if (!majukanUlar()) {
      statusGame = STATUS_KALAH;
      tampilkanLayarKalah();
      Serial.print("Game over. Skor akhir: ");
      Serial.println(skor);
    }
  }
}
