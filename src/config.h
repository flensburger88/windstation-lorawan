#pragma once
// ---------------------------------------------------------------------------
// Heltec WiFi LoRa 32 V3 – feste Pins der Platine
// ---------------------------------------------------------------------------
#define PIN_PRG        0    // PRG-Taster (LOW = gedrückt)
#define PIN_LED        35   // weiße LED
#define PIN_VEXT       36   // schaltet Vext (OLED); LOW = an
#define PIN_OLED_SDA   17
#define PIN_OLED_SCL   18
#define PIN_OLED_RST   21
#define PIN_VBAT       1    // Akkuspannung über Teiler 390k/100k
#define PIN_VBAT_CTRL  37   // gibt den Teiler frei
#define VBAT_CTRL_ON   LOW  // V3.0/3.1: LOW, V3.2: HIGH (bei 0 V umdrehen)
#define VBAT_FACTOR    4.9f

// SX1262
#define LORA_SCK   9
#define LORA_MISO  11
#define LORA_MOSI  10
#define LORA_NSS   8
#define LORA_RST   12
#define LORA_BUSY  13
#define LORA_DIO1  14
#define LORA_TCXO_V 1.8f

// ---------------------------------------------------------------------------
// Windsensor: hier auswählen. Neuer Sensor = Klasse nach sensors/wind_sensor.h
// plus Eintrag hier und in sensors/wind_sensor.cpp
// ---------------------------------------------------------------------------
#define WIND_SENSOR_DAVIS  1
#define WIND_SENSOR        WIND_SENSOR_DAVIS

// Nordabgleich: Grad, die auf die Rohrichtung addiert werden (Montage am Mast)
#define VANE_OFFSET_DEG    0

// ---------------------------------------------------------------------------
// Davis 6410 (an Header J3; beides RTC-GPIOs -> später ULP-Zähler möglich)
// ---------------------------------------------------------------------------
#define PIN_ANEMO  6    // Reed-Kontakt gegen GND, 100k Pull-up auf 3V3
#define PIN_VANE   7    // ADC1_CH6, Schleifer (grün) des Davis-Potis

// Anemometer Davis 6410: V[mph] = P * 2,25 / T, also 1,0058 m/s pro Hz (1 Puls je Umdrehung)
#define ANEMO_MS_PER_HZ    1.0058f
#define ANEMO_DEBOUNCE_US  3000      // Reed prellt; 3 ms erlauben > 300 Hz

// Windfahne Davis: 20k-Poti, 3V3 -> R2 -> gelb, rot = GND, grün = Schleifer.
// Die Spannung am Schleifer steigt linear von 0 (0°) bis VANE_FULL_MV (360°).
#define VANE_R2_OHM        100000.0f
#define VANE_POT_OHM       18800.0f  // Nennwert 20k; abgeglichen am Endwert (~522 mV) im Drehtest
#define VANE_FULL_MV       (3300.0f * VANE_POT_OHM / (VANE_POT_OHM + VANE_R2_OHM))  // 100k: 522 mV
#define VANE_ATTEN         ADC_0db   // Messbereich bis 950 mV; bei R2 = 10k (2200 mV): ADC_11db
#define VANE_MAX_MV        (VANE_FULL_MV * 1.25f)  // darüber: Masse (rot) fehlt
// Kontrollmessung mit internem Pull-up (~45k): am Poti steigt der Wert nur wenig,
// ein offener Schleifer läuft an den Anschlag
#define VANE_OPEN_RAW      3800      // von 4095
// Das Poti hat bei Nord eine Lücke ohne Kontakt: offen + zuletzt so nah an Nord = 0°
#define VANE_GAP_DEG       40
#define VANE_SETTLE_MS     5         // Umschaltzeit, reicht auch mit 100 nF an GPIO7

// ---------------------------------------------------------------------------
// LoRaWAN / Sende-Logik (Prototyp: festes Intervall, Tag/Nacht kommt später)
// ---------------------------------------------------------------------------
#define LORAWAN_FPORT        1
#define LORAWAN_JOIN_DR      0    // EU868: DR0 = SF12 (max. Reichweite), DR3 = SF9
#define LORAWAN_SCAN_GUARD_MS 200 // RX-Fenster ±200 ms; mit 10 ms (RadioLib-Standard) scheitert der SF12-Join
#define SEND_INTERVAL_MIN    5    // TTN Fair Use: <= 30 s Airtime pro Tag
#define MANUAL_MIN_SPACING_S 30   // PRG-Taste: frühestens alle 30 s
#define MAX_QUEUED_MINUTES   15
