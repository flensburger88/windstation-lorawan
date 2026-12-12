#pragma once
#include <Arduino.h>

// Ein Messwert, unabhängig von der Bauart des Sensors
struct WindSample {
  float    speed  = 0;    // m/s, Mittel seit dem letzten Messwert
  int16_t  dirDeg = -1;   // 0..359 ohne Nordabgleich, -1 = ungültig
  uint16_t rawDir = 0;    // Rohwert der Richtung für Anzeige und Payload (Davis: mV)
};

// Schnittstelle für alle Windsensoren. Mittelwert, Böe, Richtungsmittel,
// Nordabgleich und Funk liegen außerhalb und kennen nur diese Klasse.
class WindSensor {
 public:
  virtual ~WindSensor() = default;
  virtual const char* name() const = 0;
  virtual void begin() = 0;
  // Wird etwa jede Sekunde aufgerufen und darf nicht auf den Sensor warten.
  // dtMs = Zeit seit dem letzten gelieferten Messwert; false = noch nichts Neues.
  virtual bool read(uint32_t dtMs, WindSample& out) = 0;
  // Sensorspezifische Rohwerte für die serielle Ausgabe (Kalibrierung)
  virtual void printDebug(Print& out) const {}
};

// Liefert den in config.h mit WIND_SENSOR gewählten Sensor
WindSensor& windSensor();
