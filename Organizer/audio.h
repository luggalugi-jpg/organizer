#pragma once
// Ton über den Lautsprecher-Anschluss (Audio-Codec ES8311 + Verstärker).
// Klänge werden im Programm erzeugt, es werden keine Sounddateien gebraucht.
//
// Pins ES3C40P: MCLK IO4, BCLK IO5, DOUT IO6, LRCK IO7, Verstärker-Enable IO1 (LOW = an)
// Der ES8311 hängt am I2C-Bus von Touch und Sensor (Adresse 0x18).

#include <ESP_I2S.h>
#include "config.h"

#define AUD_PIN_MCLK 4
#define AUD_PIN_BCLK 5
#define AUD_PIN_DOUT 6
#define AUD_PIN_WS   7
#define AUD_PIN_EN   1
#define AUD_RATE     16000
static uint8_t ES8311_ADDR = 0x18;          // 0x18 oder 0x19 (je nach Board)
static char    aud_status[96] = "";        // Diagnose für die Anzeige
static char    i2c_found[64]  = "";        // gefundene I2C-Adressen

enum SoundId { SOUND_REMIND = 1, SOUND_TEST = 2, SOUND_DONE = 3, SOUND_NOW = 4 };

// Merker im RTC-Speicher: Gab es während eines Tons einen Neustart?
// (z. B. Spannungseinbruch durch den Verstärker an einem schwachen USB-Anschluss)
RTC_NOINIT_ATTR static uint32_t aud_guard;      // 0xA0D10001 = Ton lief gerade
RTC_NOINIT_ATTR static uint32_t aud_resets;     // Anzahl solcher Neustarts
static int  aud_volume = SOUND_VOLUME;
static bool aud_resetDuringSound = false;

static I2SClass      aud_i2s;
static QueueHandle_t aud_queue = nullptr;
static bool          aud_ok    = false;

static bool esWrite(uint8_t reg, uint8_t val) {
  uint8_t b[2] = {reg, val};
  return !lgfx::i2c::transactionWrite(ORG_I2C_PORT, ES8311_ADDR, b, 2, 100000).has_error();
}
static bool esRead(uint8_t reg, uint8_t& val) {
  return !lgfx::i2c::transactionWriteRead(ORG_I2C_PORT, ES8311_ADDR, &reg, 1, &val, 1, 100000).has_error();
}

// Lautstärke 0–100 (Codec-Ausgangspegel)
static void audioSetVolume(int vol) {
  if (vol < 0) vol = 0; if (vol > 100) vol = 100;
  esWrite(0x32, vol == 0 ? 0 : (uint8_t)(vol * 256 / 100 - 1));
}

// Initialisierung nach dem Treiber von Espressif (esp-bsp/es8311),
// MCLK 4,096 MHz (256 x 16 kHz), 16 Bit, I2S, Codec als Slave.
// I2C-Bus durchsuchen (nur zur Diagnose)
static void i2cScan() {
  i2c_found[0] = 0;
  for (uint8_t a = 0x08; a < 0x78; a++) {
    uint8_t r = 0, v;
    if (!lgfx::i2c::transactionWriteRead(ORG_I2C_PORT, a, &r, 1, &v, 1, 100000).has_error()) {
      char t[8]; snprintf(t, sizeof(t), "%s0x%02X", i2c_found[0] ? " " : "", a);
      strncat(i2c_found, t, sizeof(i2c_found) - strlen(i2c_found) - 1);
    }
  }
  Serial.printf("I2C-Geräte: %s\n", i2c_found[0] ? i2c_found : "keine");
}

static bool es8311Init() {
  uint8_t v;
  bool found = false;
  for (uint8_t a : {0x18, 0x19}) {             // Chip-ID lesen = Chip vorhanden?
    ES8311_ADDR = a;
    if (esRead(0xFD, v)) { found = true; break; }
  }
  if (!found) return false;
  Serial.printf("ES8311 an 0x%02X, ID 0x%02X\n", ES8311_ADDR, v);
  esWrite(0x00, 0x1F); delay(20);
  esWrite(0x00, 0x00);
  esWrite(0x00, 0x80);                         // einschalten
  esWrite(0x01, 0x3F);                         // MCLK vom Pin, alle Takte an
  esRead(0x06, v); v &= ~0x20; esWrite(0x06, v);
  // Taktteiler für 4,096 MHz / 16 kHz
  esRead(0x02, v); v &= 0x07; esWrite(0x02, v);            // pre_div 1, mult 1x
  esWrite(0x03, 0x10);                                      // ss, adc_osr
  esWrite(0x04, 0x10);                                      // dac_osr
  esWrite(0x05, 0x00);                                      // adc/dac div 1
  esRead(0x06, v); v = (v & 0xE0) | 0x03; esWrite(0x06, v); // bclk div 4
  esRead(0x07, v); v &= 0xC0; esWrite(0x07, v);             // lrck_h
  esWrite(0x08, 0xFF);                                      // lrck_l
  // Format: Slave, I2S, 16 Bit
  esRead(0x00, v); v &= 0xBF; esWrite(0x00, v);
  esWrite(0x09, 0x0C);
  esWrite(0x0A, 0x0C);
  // Analogteil und DAC einschalten
  esWrite(0x0D, 0x01);
  esWrite(0x0E, 0x02);
  esWrite(0x12, 0x00);
  esWrite(0x13, 0x10);
  esWrite(0x1C, 0x6A);
  esWrite(0x37, 0x08);
  esRead(0x31, v); v &= ~0x60; esWrite(0x31, v);            // Stummschaltung aus
  audioSetVolume(aud_volume);
  return true;
}

// ---------- Klangerzeugung ----------

// Glockenton: Grundton + leicht verstimmte Obertöne, exponentiell abklingend
static inline float bellSample(float f, float t, float decay) {
  if (t < 0) return 0;
  float env = expf(-t * decay) * (t < 0.006f ? t / 0.006f : 1.0f);
  float w = 2.0f * (float)M_PI * f * t;
  return env * (sinf(w) + 0.45f * sinf(2.003f * w) * expf(-t * 4.0f) + 0.18f * sinf(3.01f * w) * expf(-t * 7.0f));
}

struct Note { float freq; float start; float decay; float amp; };

static void renderNotes(const Note* notes, int n, float duration) {
  const int CH = 256;
  static int16_t buf[CH * 2];
  int total = (int)(duration * AUD_RATE);
  for (int i0 = 0; i0 < total; i0 += CH) {
    for (int k = 0; k < CH; k++) {
      float t = (i0 + k) / (float)AUD_RATE;
      float s = 0;
      for (int j = 0; j < n; j++) s += notes[j].amp * bellSample(notes[j].freq, t - notes[j].start, notes[j].decay);
      s *= 0.30f;
      if (s > 1) s = 1; if (s < -1) s = -1;
      int16_t v = (int16_t)(s * 30000);
      buf[2 * k] = v; buf[2 * k + 1] = v;
    }
    aud_i2s.write((uint8_t*)buf, sizeof(buf));
  }
}

static void writeSilence(int ms) {
  static int16_t z[256 * 2] = {0};
  int frames = AUD_RATE * ms / 1000;
  for (int i = 0; i < frames; i += 256) aud_i2s.write((uint8_t*)z, sizeof(z));
}

static void playSoundNow(int id) {
  aud_guard = 0xA0D10001;
  digitalWrite(AUD_PIN_EN, LOW);       // Verstärker an
  writeSilence(40);
  if (id == SOUND_REMIND || id == SOUND_TEST) {
    // aufsteigender Dreiklang (G5 – H5 – D6), zweimal
    const Note n[] = {
      {783.99f, 0.00f, 3.2f, 1.0f}, {987.77f, 0.22f, 3.2f, 0.9f}, {1174.66f, 0.44f, 2.6f, 1.0f},
      {783.99f, 1.30f, 3.2f, 0.9f}, {987.77f, 1.52f, 3.2f, 0.8f}, {1174.66f, 1.74f, 2.4f, 0.9f},
    };
    renderNotes(n, id == SOUND_TEST ? 3 : 6, id == SOUND_TEST ? 1.6f : 2.9f);
  } else if (id == SOUND_NOW) {
    const Note n[] = { {1174.66f, 0.0f, 2.8f, 1.0f}, {783.99f, 0.25f, 2.5f, 1.0f} };
    renderNotes(n, 2, 1.6f);
  } else if (id == SOUND_DONE) {
    const Note n[] = { {1318.5f, 0.0f, 14.0f, 0.7f}, {1760.0f, 0.07f, 12.0f, 0.6f} };
    renderNotes(n, 2, 0.45f);
  }
  writeSilence(80);
  digitalWrite(AUD_PIN_EN, HIGH);      // Verstärker aus (kein Rauschen)
  aud_guard = 0;
}

static void audioTask(void*) {
  int id;
  for (;;) {
    if (xQueueReceive(aud_queue, &id, portMAX_DELAY) == pdTRUE) playSoundNow(id);
  }
}

static bool audioInit() {
  pinMode(AUD_PIN_EN, OUTPUT);
  digitalWrite(AUD_PIN_EN, HIGH);
  esp_reset_reason_t rr = esp_reset_reason();
  if (rr == ESP_RST_POWERON) { aud_guard = 0; aud_resets = 0; }
  if (aud_guard == 0xA0D10001) {        // Neustart mitten im Ton
    aud_resetDuringSound = true;
    aud_resets++;
    aud_guard = 0;
    Serial.printf("Neustart während eines Tons (Grund %d, %u mal)\n", (int)rr, (unsigned)aud_resets);
  }
  if (aud_resets >= 2) {                // zweimal passiert -> Ton bis zum Ausstecken aus
    strncpy(aud_status, "Ton aus: Neustart beim Abspielen (Netzteil zu schwach?)", sizeof(aud_status));
    Serial.println(aud_status);
    return false;
  }
  if (aud_resets == 1) aud_volume = SOUND_VOLUME / 2;   // einmal passiert -> halbe Lautstärke
  aud_i2s.setPins(AUD_PIN_BCLK, AUD_PIN_WS, AUD_PIN_DOUT, -1, AUD_PIN_MCLK);
  i2cScan();
  if (!aud_i2s.begin(I2S_MODE_STD, AUD_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    Serial.println("I2S-Start fehlgeschlagen");
    strncpy(aud_status, "Kein Ton: I2S startet nicht", sizeof(aud_status));
    return false;
  }
  delay(10);
  if (!es8311Init()) {
    Serial.println("ES8311 nicht gefunden (Ton aus)");
    snprintf(aud_status, sizeof(aud_status), "Kein Ton: Audio-Chip fehlt. I2C: %s", i2c_found[0] ? i2c_found : "leer");
    return false;
  }
  snprintf(aud_status, sizeof(aud_status), "Testton (Chip 0x%02X, Lautst. %d)", ES8311_ADDR, aud_volume);
  aud_queue = xQueueCreate(4, sizeof(int));
  xTaskCreatePinnedToCore(audioTask, "audio", 8192, nullptr, 3, nullptr, 0);
  aud_ok = true;
  Serial.println("Audio bereit");
  return true;
}

static void playSound(int id) {
  if (!aud_ok) return;
  xQueueSend(aud_queue, &id, 0);
}
