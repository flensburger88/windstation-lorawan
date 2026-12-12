#include "wind_sensor.h"
#include "../config.h"

#if WIND_SENSOR == WIND_SENSOR_DAVIS
#include "davis.h"
static DavisSensor s_sensor;
#else
#error "WIND_SENSOR in config.h: unbekannter Sensor"
#endif

WindSensor& windSensor() { return s_sensor; }
