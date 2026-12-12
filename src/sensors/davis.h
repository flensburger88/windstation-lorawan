#pragma once
#include "wind_sensor.h"

// Davis 6410: Reed-Anemometer an PIN_ANEMO, 20k-Poti als Windfahne an PIN_VANE.
// Verkabelung: docs/verdrahtung-davis.png
class DavisSensor : public WindSensor {
 public:
  const char* name() const override { return "Davis"; }
  void begin() override;
  bool read(uint32_t dtMs, WindSample& out) override;
  void printDebug(Print& out) const override;

 private:
  uint32_t lastPulses_ = 0;
  uint32_t pulses_ = 0;     // seit dem letzten Messwert
  uint16_t vaneMv_ = 0;
  uint16_t pulledRaw_ = 0;  // ADC-Rohwert mit internem Pull-up (offen = Anschlag)
};
