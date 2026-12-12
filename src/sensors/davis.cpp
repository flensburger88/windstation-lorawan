#include "davis.h"
#include "../config.h"
#include <math.h>
#include <driver/adc.h>
#include <driver/rtc_io.h>

// ---------------------------------------------------------------------------
// Anemometer: Interrupt zählt Reed-Schließungen
// ---------------------------------------------------------------------------
static volatile uint32_t s_pulses = 0;
static volatile uint32_t s_lastCountUs = 0;

static void IRAM_ATTR onAnemo() {
  uint32_t now = micros();
  if (now - s_lastCountUs >= ANEMO_DEBOUNCE_US) {
    s_pulses++;
    s_lastCountUs = now;
  }
}

// ---------------------------------------------------------------------------
// Windfahne: Poti (20k), Spannung proportional zum Winkel
// ---------------------------------------------------------------------------
static uint16_t readVaneMv() {
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(PIN_VANE);
  return sum / 16;
}

// Rohwert (0..4095) mit zugeschaltetem internem Pull-up: erkennt einen offenen
// Schleifer, der sonst nur zufällige Spannungen liefert. Erst nach readVaneMv()
// aufrufen und nicht analogRead() nehmen: das setzt den Pin jedes Mal zurück
// und schaltet den Pull-up dabei wieder ab.
static uint16_t readVanePulledRaw() {
  // voller Messbereich; vor dem Pull-up, weil auch das den Pin zurücksetzt.
  // Das nächste analogReadMilliVolts() stellt wieder VANE_ATTEN ein.
  adc1_config_channel_atten(ADC1_CHANNEL_6, ADC_ATTEN_DB_12);  // = GPIO7
  rtc_gpio_pullup_en((gpio_num_t)PIN_VANE);
  delay(VANE_SETTLE_MS);
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += adc1_get_raw(ADC1_CHANNEL_6);
  rtc_gpio_pullup_dis((gpio_num_t)PIN_VANE);
  return sum / 16;
}

static int16_t decodeVane(uint16_t mv, uint16_t pulledRaw) {
  static int lastDeg = -1;  // letzter gültiger Rohwinkel
  int deg;
  if (mv > VANE_MAX_MV) return -1;
  if (pulledRaw > VANE_OPEN_RAW) {
    // Lücke des Potis bei Nord, sonst Kabelbruch. Ein Bruch fällt damit erst auf,
    // wenn die Fahne vorher nicht nahe Nord stand.
    bool nearNorth = lastDeg >= 0 && (lastDeg <= VANE_GAP_DEG || lastDeg >= 360 - VANE_GAP_DEG);
    if (!nearNorth) return -1;
    deg = 0;
  } else {
    deg = (int)lroundf(mv * 360.0f / VANE_FULL_MV);
    if (deg > 359) deg = 359;  // Bauteiltoleranz am oberen Ende
    lastDeg = deg;
  }
  return deg;
}

// ---------------------------------------------------------------------------
void DavisSensor::begin() {
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_VANE, VANE_ATTEN);
  pinMode(PIN_ANEMO, INPUT_PULLUP);  // zusätzlich externer Pull-up R1
  attachInterrupt(digitalPinToInterrupt(PIN_ANEMO), onAnemo, FALLING);
}

bool DavisSensor::read(uint32_t dtMs, WindSample& out) {
  noInterrupts();
  uint32_t p = s_pulses;
  interrupts();
  pulses_ = p - lastPulses_;
  lastPulses_ = p;

  vaneMv_ = readVaneMv();
  pulledRaw_ = readVanePulledRaw();

  out.speed  = pulses_ * 1000.0f / dtMs * ANEMO_MS_PER_HZ;
  out.dirDeg = decodeVane(vaneMv_, pulledRaw_);
  out.rawDir = vaneMv_;
  return true;
}

void DavisSensor::printDebug(Print& out) const {
  out.printf("%3lu Imp | %4u mV | Pruef %4u", (unsigned long)pulses_, vaneMv_, pulledRaw_);
}
