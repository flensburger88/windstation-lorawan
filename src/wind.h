#pragma once
#include <Arduino.h>

// Ein Minutenwert, so wie er in den Payload geht
struct MinuteRecord {
  uint16_t avgDms;   // Mittelwert in 0,1 m/s
  uint16_t gustDms;  // Böe (max. 3-s-Mittel) in 0,1 m/s
  uint8_t  dir;      // Richtung in 1,5°-Schritten (0..239), 255 = ungültig
};

// Live-Werte der letzten Sekunde (Anzeige + Kalibrierung)
struct LiveValues {
  float    speed;      // m/s, letzter Messwert
  float    gustMinute; // m/s, bisherige Böe der laufenden Minute
  uint16_t rawDir;     // Rohwert der Richtung (Davis: mV)
  int16_t  dirDeg;     // mit Nordabgleich, -1 = ungültig
};

void windBegin();
bool windTick();                         // true, wenn ein neuer Messwert vorliegt
bool windMinuteReady(MinuteRecord& out); // true, wenn eine Minute fertig ist
const LiveValues& windLive();
void windPrintDebug(Print& out);         // Rohwerte des Sensors
const char* compassName(int deg);
