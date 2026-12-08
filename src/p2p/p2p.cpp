// A/B-Funktest zwischen zwei Heltec V3 ohne LoRaWAN/TTN.
//   pio run -e p2p_tx -t upload --upload-port COMx   (Sender)
//   pio run -e p2p_rx -t upload --upload-port COMy   (Empfänger)
// Der Sender schickt alle 5 s ein Paket mit Zähler, abwechselnd mit SF9 und SF12
// auf 869,525 MHz (TTN-RX2-Frequenz, 10-%-Band). Der Empfänger zeigt RSSI, SNR
// und verlorene Pakete. Beide Richtungen testen: danach die Rollen tauschen.
#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>
#include <U8g2lib.h>
#include "../config.h"

static SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY);
static U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, PIN_OLED_RST, PIN_OLED_SCL, PIN_OLED_SDA);

static const float FREQ = 869.525;
static volatile bool rxFlag = false;
static void IRAM_ATTR onDio1() { rxFlag = true; }

static void show(const char* a, const char* b, const char* c, const char* d) {
  display.clearBuffer();
  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(0, 10, a); display.drawStr(0, 26, b);
  display.drawStr(0, 42, c); display.drawStr(0, 58, d);
  display.sendBuffer();
}

static int16_t setSf(uint8_t sf) {
  return radio.setSpreadingFactor(sf);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_VEXT, OUTPUT);
  digitalWrite(PIN_VEXT, LOW);
  delay(50);
  display.begin();
  pinMode(PIN_LED, OUTPUT);

  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
  // freq, bw, sf, cr, sync word (öffentlich wie LoRaWAN), power, preamble, TCXO
  int16_t st = radio.begin(FREQ, 125.0, 9, 5, RADIOLIB_SX126X_SYNC_WORD_PUBLIC, 14, 8, LORA_TCXO_V);
  radio.setRxBoostedGainMode(true);
  Serial.printf("\n=== P2P-Test %s, begin=%d, %.3f MHz ===\n", P2P_TX ? "SENDER" : "EMPFAENGER", st, FREQ);
#if !P2P_TX
  radio.setDio1Action(onDio1);
  radio.startReceive();
  show("P2P EMPFAENGER", "warte auf Pakete", "869.525 MHz", "SF9/SF12");
#endif
}

#if P2P_TX
void loop() {
  static uint32_t n = 0;
  uint8_t sf = (n % 2 == 0) ? 9 : 12;
  setSf(sf);
  char msg[24];
  snprintf(msg, sizeof(msg), "WS#%lu SF%u", (unsigned long)n, sf);
  digitalWrite(PIN_LED, HIGH);
  uint32_t t0 = millis();
  int16_t st = radio.transmit(msg);
  uint32_t toa = millis() - t0;
  digitalWrite(PIN_LED, LOW);
  Serial.printf("TX %s -> %d (%lu ms)\n", msg, st, (unsigned long)toa);
  char l2[24]; snprintf(l2, sizeof(l2), "#%lu SF%u st=%d", (unsigned long)n, sf, st);
  show("P2P SENDER", l2, "869.525 MHz 14 dBm", "alle 5 s");
  n++;
  // Pause so wählen, dass das 10-%-Band eingehalten wird (SF12 ~1,2 s Airtime)
  delay(sf == 12 ? 12000 : 3000);
}
#else
void loop() {
  // Empfänger probiert abwechselnd SF9 und SF12, je 12 s lang
  static uint32_t lastSwitch = 0, rxCount = 0;
  static uint8_t sf = 9;
  static long lastNum = -1;
  if (millis() - lastSwitch > 12000) {
    sf = (sf == 9) ? 12 : 9;
    setSf(sf);
    radio.startReceive();
    lastSwitch = millis();
  }
  if (!rxFlag) return;
  rxFlag = false;
  String s;
  int16_t st = radio.readData(s);
  float rssi = radio.getRSSI(), snr = radio.getSNR();
  radio.startReceive();
  if (st == RADIOLIB_ERR_NONE) {
    rxCount++;
    long num = -1;
    sscanf(s.c_str(), "WS#%ld", &num);
    Serial.printf("RX '%s' RSSI %.0f dBm SNR %.1f dB (Empfaenger SF%u, Nr. %lu)\n",
                  s.c_str(), rssi, snr, sf, (unsigned long)rxCount);
    char l2[24], l3[24], l4[24];
    snprintf(l2, sizeof(l2), "%s", s.c_str());
    snprintf(l3, sizeof(l3), "RSSI %.0f SNR %.1f", rssi, snr);
    snprintf(l4, sizeof(l4), "empfangen: %lu", (unsigned long)rxCount);
    show("P2P EMPFAENGER", l2, l3, l4);
    digitalWrite(PIN_LED, HIGH); delay(50); digitalWrite(PIN_LED, LOW);
    lastNum = num;
  } else {
    Serial.printf("RX-Fehler %d (RSSI %.0f)\n", st, rssi);
  }
}
#endif
