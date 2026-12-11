// Feldtest: LoRaWAN-Abdeckung prüfen, ohne Laptop (Heltec V3 an Powerbank)
//
//   pio run -e feldtest -t upload
//
// Ablauf:
//  - Join mit SF12 (DR0), bei Fehlschlag alle 60 s neu (oder PRG-Taste)
//  - Nach dem Join alle 2 min ein kurzer Uplink mit LinkCheck, fest SF12 (kein ADR)
//    -> Display zeigt Anzahl Gateways, Reserve (dB) und Downlink-RSSI/SNR
//  - PRG-Taste: sofort messen (Join-Versuch bzw. Uplink), frühestens alle 30 s
//  - Alle Ergebnisse landen in /feldtest.csv (LittleFS). Seriell: d = Log ausgeben, c = Log löschen
//
// Auch ohne Join ist jeder Versuch eine Messung: In der TTN-Konsole (Live data)
// steht bei jedem Join-Request, welche Gateways ihn mit welchem RSSI/SNR gehört haben.
#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <U8g2lib.h>
#include "../config.h"
#include "../secrets.h"

#ifndef FT_DR
#define FT_DR              0        // EU868 DR0 = SF12, maximale Reichweite
#endif
#define FT_JOIN_RETRY_MS   60000UL
#define FT_UPLINK_MS       120000UL // SF12 ~1,2 s Airtime -> ~1 % Duty Cycle
#define FT_MANUAL_MIN_MS   30000UL
#define FT_LOG             "/feldtest.csv"

static SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY);
static LoRaWANNode node(&radio, &EU868);
static Preferences store;
static U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, PIN_OLED_RST, PIN_OLED_SCL, PIN_OLED_SDA);

static uint8_t appKey[] = LW_APP_KEY;
static uint8_t nwkKey[] = LW_NWK_KEY;

static bool radioOk = false, joined = false, busy = false;
static uint32_t joinTries = 0, uplinks = 0, linkOk = 0;
static uint32_t nextActionMs = 0, lastActionMs = 0, lastResultMs = 0;
static int16_t lastErr = 0;
static int lastMargin = -1, lastGw = -1;
static float lastDlRssi = NAN, lastDlSnr = NAN;
static uint16_t vbatMv = 0;
static bool fsOk = false;

// ---------------------------------------------------------------------------
static uint16_t readVbatMv() {
  pinMode(PIN_VBAT_CTRL, OUTPUT);
  digitalWrite(PIN_VBAT_CTRL, VBAT_CTRL_ON);
  delay(5);
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(PIN_VBAT);
  digitalWrite(PIN_VBAT_CTRL, !VBAT_CTRL_ON);
  return (uint16_t)(sum / 8 * VBAT_FACTOR);
}

static void logLine(const char* fmt, ...) {
  char buf[128];
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
  Serial.printf("[%6lu s] %s\n", millis() / 1000, buf);
  if (!fsOk) return;
  File f = LittleFS.open(FT_LOG, FILE_APPEND);
  if (f) { f.printf("%lu,%s\n", millis() / 1000, buf); f.close(); }
}

static void dumpLog() {
  File f = LittleFS.open(FT_LOG, FILE_READ);
  if (!f) { Serial.println(F("(kein Log)")); return; }
  Serial.println(F("--- /feldtest.csv (uptime_s,ereignis,...) ---"));
  while (f.available()) Serial.write(f.read());
  f.close();
  Serial.println(F("--- Ende ---"));
}

// ---------------------------------------------------------------------------
static void draw() {
  char l[32];
  display.clearBuffer();
  display.setFont(u8g2_font_7x13B_tf);
  if (!radioOk)      display.drawStr(0, 12, "FUNK FEHLER");
  else if (busy)     display.drawStr(0, 12, joined ? "SENDE ..." : "JOIN ...");
  else if (joined)   display.drawStr(0, 12, "JOIN OK");
  else               display.drawStr(0, 12, joinTries ? "KEIN JOIN" : "START");

  display.setFont(u8g2_font_6x10_tf);
  snprintf(l, sizeof(l), "Joins %lu  Uplinks %lu", (unsigned long)joinTries, (unsigned long)uplinks);
  display.drawStr(0, 25, l);
  if (lastGw >= 0) snprintf(l, sizeof(l), "Link %d GW, %d dB", lastGw, lastMargin);
  else if (lastErr) snprintf(l, sizeof(l), "Fehler %d", lastErr);
  else             snprintf(l, sizeof(l), "Link: --");
  display.drawStr(0, 37, l);
  if (!isnan(lastDlRssi)) snprintf(l, sizeof(l), "DL %.0f dBm %.1f dB", lastDlRssi, lastDlSnr);
  else                    snprintf(l, sizeof(l), "DL: --");
  display.drawStr(0, 49, l);
  uint32_t ago = lastResultMs ? (millis() - lastResultMs) / 1000 : 0;
  int32_t next = (int32_t)(nextActionMs - millis()) / 1000;
  if (next < 0) next = 0;
  snprintf(l, sizeof(l), "vor %lus nae %lds %.2fV", (unsigned long)ago, (long)next, vbatMv / 1000.0f);
  display.drawStr(0, 61, l);
  display.sendBuffer();
}

// ---------------------------------------------------------------------------
static void restoreNonces() {
  store.begin("lorawan", true);
  if (store.isKey("nonces")) {
    uint8_t buf[RADIOLIB_LORAWAN_NONCES_BUF_SIZE];
    store.getBytes("nonces", buf, sizeof(buf));
    node.setBufferNonces(buf);
  }
  store.end();
}

static void saveNonces() {
  store.begin("lorawan", false);
  store.putBytes("nonces", node.getBufferNonces(), RADIOLIB_LORAWAN_NONCES_BUF_SIZE);
  store.end();
}

// RX-Fenster-Toleranz: RadioLib-Standard 10 ms ist bei SF12 zu knapp (Join-Accept wird verpasst)
#ifndef FT_SCAN_GUARD_MS
#define FT_SCAN_GUARD_MS   200
#endif

static void doJoin() {
  busy = true; draw();
  joinTries++;
  node.beginOTAA(LW_JOIN_EUI, LW_DEV_EUI, nwkKey, appKey);
  restoreNonces();
  int16_t st = node.activateOTAA(FT_DR);
  saveNonces();  // nie während des Joins resetten, sonst doppelte DevNonce
  busy = false;
  lastResultMs = millis();
  vbatMv = readVbatMv();
  if (st == RADIOLIB_LORAWAN_NEW_SESSION) {
    joined = true;
    lastErr = 0;
    node.setADR(false);
    node.setDatarate(FT_DR);
    logLine("JOIN_OK,versuch=%lu,akku_mv=%u", (unsigned long)joinTries, vbatMv);
    nextActionMs = millis() + 5000;  // gleich die erste LinkCheck-Messung
  } else {
    lastErr = st;
    logLine("JOIN_FAIL,versuch=%lu,code=%d,akku_mv=%u", (unsigned long)joinTries, st, vbatMv);
    nextActionMs = millis() + FT_JOIN_RETRY_MS;
  }
}

static void doUplink() {
  busy = true; draw();
  vbatMv = readVbatMv();
  // 3 Byte: Kennung 0xFE (Feldtest), Akku mV
  uint8_t up[3] = {0xFE, (uint8_t)(vbatMv >> 8), (uint8_t)(vbatMv & 0xFF)};
  node.sendMacCommandReq(RADIOLIB_LORAWAN_MAC_LINK_CHECK);
  uint8_t down[64];
  size_t downLen = sizeof(down);
  LoRaWANEvent_t evUp, evDown;
  int16_t st = node.sendReceive(up, sizeof(up), 2, down, &downLen, false, &evUp, &evDown);
  busy = false;
  lastResultMs = millis();
  nextActionMs = millis() + FT_UPLINK_MS;
  if (st < RADIOLIB_ERR_NONE) {
    lastErr = st;
    logLine("UP_FAIL,code=%d", st);
    return;
  }
  uplinks++;
  lastErr = 0;
  uint8_t margin = 0, gw = 0;
  bool lc = node.getMacLinkCheckAns(&margin, &gw) == RADIOLIB_ERR_NONE;
  if (st > 0) { lastDlRssi = radio.getRSSI(); lastDlSnr = radio.getSNR(); }
  if (lc) {
    linkOk++;
    lastMargin = margin; lastGw = gw;
    logLine("UP_OK,fcnt=%lu,dr=%u,gw=%u,reserve_db=%u,dl_rssi=%.0f,dl_snr=%.1f,akku_mv=%u",
            (unsigned long)evUp.fCnt, evUp.datarate, gw, margin, lastDlRssi, lastDlSnr, vbatMv);
  } else {
    lastMargin = -1; lastGw = -1;
    logLine("UP_OHNE_LINKCHECK,fcnt=%lu,dr=%u,akku_mv=%u", (unsigned long)evUp.fCnt, evUp.datarate, vbatMv);
  }
}

// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_PRG, INPUT_PULLUP);
  pinMode(PIN_VEXT, OUTPUT);
  digitalWrite(PIN_VEXT, LOW);
  delay(50);
  display.begin();

  fsOk = LittleFS.begin(true);
  Serial.println(F("\n=== Windstation Kollund - FELDTEST ==="));
  Serial.println(F("Seriell: d = Log ausgeben, c = Log loeschen. PRG = sofort messen."));
  vbatMv = readVbatMv();

  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
  int16_t st = radio.begin(868.1, 125.0, 9, 7, RADIOLIB_SX126X_SYNC_WORD_PRIVATE, 14, 8, LORA_TCXO_V);
  radioOk = (st == RADIOLIB_ERR_NONE) && LW_DEV_EUI != 0;
  if (radioOk) radio.setRxBoostedGainMode(true);
  node.scanGuard = FT_SCAN_GUARD_MS;
  logLine("BOOT,radio=%d,akku_mv=%u", st, vbatMv);
  nextActionMs = millis() + 2000;
  draw();
}

void loop() {
  // serielle Befehle
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'd') dumpLog();
    if (c == 'c') { LittleFS.remove(FT_LOG); Serial.println(F("Log geloescht")); }
  }

  // PRG-Taste
  static bool lastBtn = HIGH;
  bool btn = digitalRead(PIN_PRG);
  bool pressed = lastBtn == HIGH && btn == LOW;
  lastBtn = btn;
  if (pressed) {
    if (millis() - lastActionMs >= FT_MANUAL_MIN_MS) nextActionMs = millis();
    else Serial.println(F("PRG: zu frueh, Mindestabstand 30 s"));
  }

  if (radioOk && (int32_t)(millis() - nextActionMs) >= 0) {
    lastActionMs = millis();
    digitalWrite(PIN_LED, HIGH);
    if (joined) doUplink(); else doJoin();
    digitalWrite(PIN_LED, LOW);
  }

  static uint32_t lastDraw = 0;
  if (millis() - lastDraw > 1000) { lastDraw = millis(); draw(); }
}
