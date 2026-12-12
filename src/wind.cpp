#include "wind.h"
#include "config.h"
#include "sensors/wind_sensor.h"
#include <math.h>

// ---------------------------------------------------------------------------
// Aggregation: macht aus den Messwerten eines beliebigen Sensors Minutenwerte
// ---------------------------------------------------------------------------
static LiveValues s_live;
static uint32_t s_lastPollMs = 0, s_lastSampleMs = 0, s_minuteStartMs = 0;

// Messwerte der letzten mindestens 3 s für die Böe (WMO: 3-s-Mittel)
static float    s_ringDist[3];  // Windweg in m = Geschwindigkeit * Dauer
static uint32_t s_ringMs[3];
static uint8_t  s_ringPos = 0;

// laufende Minute
static float    s_minDist = 0;
static uint32_t s_minMs = 0;  // durch Messwerte abgedeckte Zeit
static float    s_minGust = 0, s_sumX = 0, s_sumY = 0;
static uint16_t s_dirSamples = 0;
static bool     s_minuteReady = false;
static MinuteRecord s_minuteRec;

void windBegin() {
  windSensor().begin();
  Serial.printf("Windsensor: %s\n", windSensor().name());
  s_lastPollMs = s_lastSampleMs = s_minuteStartMs = millis();
}

static void closeMinute() {
  if (s_minMs > 0) {  // ohne einen einzigen Messwert gibt es keinen Minutenwert
    float avg = s_minDist * 1000.0f / s_minMs;
    float gust = s_minGust < avg ? avg : s_minGust;
    s_minuteRec.avgDms  = (uint16_t)lroundf(avg * 10);
    s_minuteRec.gustDms = (uint16_t)lroundf(gust * 10);
    if (s_dirSamples == 0) {
      s_minuteRec.dir = 255;
    } else {
      float deg = atan2f(s_sumX, s_sumY) * 180.0f / PI;
      if (deg < 0) deg += 360;
      s_minuteRec.dir = (uint8_t)(lroundf(deg / 1.5f) % 240);
    }
    s_minuteReady = true;
  }
  s_minDist = s_minGust = s_sumX = s_sumY = 0;
  s_minMs = 0;
  s_dirSamples = 0;
}

static void addSample(const WindSample& s, uint32_t dt) {
  float dist = s.speed * dt / 1000.0f;
  s_live.speed = s.speed;
  s_live.rawDir = s.rawDir;
  s_live.dirDeg = s.dirDeg < 0 ? -1 : ((s.dirDeg + VANE_OFFSET_DEG) % 360 + 360) % 360;

  // Böe über die letzten 3 Werte; Sensoren mit langsamerem Takt decken damit mehr als 3 s ab
  s_ringDist[s_ringPos] = dist;
  s_ringMs[s_ringPos] = dt;
  s_ringPos = (s_ringPos + 1) % 3;
  if (s_ringMs[0] && s_ringMs[1] && s_ringMs[2]) {
    float g = (s_ringDist[0] + s_ringDist[1] + s_ringDist[2]) * 1000.0f / (s_ringMs[0] + s_ringMs[1] + s_ringMs[2]);
    if (g > s_minGust) s_minGust = g;
  }
  s_live.gustMinute = s_minGust;

  // Richtung: Vektormittel, gewichtet mit der Geschwindigkeit
  if (s_live.dirDeg >= 0) {
    float v = s.speed > 0.05f ? s.speed : 0.05f;  // bei Flaute trotzdem Richtung
    float rad = s_live.dirDeg * PI / 180.0f;
    s_sumX += v * sinf(rad);
    s_sumY += v * cosf(rad);
    s_dirSamples++;
  }
  s_minDist += dist;
  s_minMs += dt;
}

bool windTick() {
  uint32_t now = millis();
  if (now - s_lastPollMs < 1000) return false;
  s_lastPollMs = now;

  WindSample sample;
  uint32_t dt = now - s_lastSampleMs;
  bool fresh = windSensor().read(dt, sample);
  if (fresh) {
    s_lastSampleMs = now;
    addSample(sample, dt);
  }
  if (now - s_minuteStartMs >= 60000) {  // nach der Uhr, auch wenn der Sensor schweigt
    s_minuteStartMs = now;
    closeMinute();
  }
  return fresh;
}

bool windMinuteReady(MinuteRecord& out) {
  if (!s_minuteReady) return false;
  out = s_minuteRec;
  s_minuteReady = false;
  return true;
}

void windPrintDebug(Print& out) { windSensor().printDebug(out); }

const LiveValues& windLive() { return s_live; }

const char* compassName(int deg) {
  static const char* names[16] = {"N","NNO","NO","ONO","O","OSO","SO","SSO",
                                  "S","SSW","SW","WSW","W","WNW","NW","NNW"};
  if (deg < 0) return "?";
  return names[((deg * 10 + 112) / 225) % 16];
}
