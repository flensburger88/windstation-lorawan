# Windstation Kollund – Prototyp

Heltec WiFi LoRa 32 V3 (HTIT-WB32LAF) liest ein Reed-Anemometer und eine Windfahne (Davis, 20-kΩ-Poti)
aus und sendet Minutenwerte per LoRaWAN an TTN.

![Verdrahtung](docs/verdrahtung-davis.png)

## Reihenfolge

1. **Sensor ausmessen** (Multimeter, Ohm): Rot–Gelb konstant ca. 20 kΩ, Rot–Grün läuft beim Drehen der Fahne
   gleitend von 0 bis 20 kΩ, Schwarz–Rot schaltet beim Drehen der Schalen.
2. **Verdrahten** wie in der Skizze: Rot an GND, Schwarz an GPIO6 (100 kΩ nach 3V3), Grün an GPIO7,
   Gelb über 100 kΩ an 3V3. Reserve-Pins und Energieversorgung: `docs/verdrahtung.png`
   (die Fahne ist dort noch für ein Widerstandsnetz gezeichnet).
3. **Sensortest ohne Funk:**
   ```
   pio run -e sensortest -t upload -t monitor
   ```
   Pro Sekunde kommt eine Zeile `m/s | Böe | Richtung | Rohwerte des Sensors` (Davis: Impulse, mV, Prüfwert).
   - Schalen drehen: Pulse zählen hoch, 1 Puls je Umdrehung.
   - Fahne langsam drehen: ca. 0 bis 520 mV, gleitend, nach Süden ca. 260 mV. `?` heißt: Wert zu hoch oder offen.
4. **Antenne anstecken** (IPEX). Ohne Antenne nie mit Funk starten.
5. **TTN:** Application und End Device anlegen (manuell, Europe 863-870 MHz SF9,
   *LoRaWAN Specification 1.1.0*, *RP001 Regional Parameters 1.1 revision A*), DevEUI/JoinEUI/AppKey/NwkKey
   generieren und in `src/secrets.h` eintragen (Vorlage `secrets.h.example`).
   Payload-Formatter: `ttn/payload-formatter.js` als „Custom JavaScript formatter“.
6. **LoRaWAN-Test:**
   ```
   pio run -e lorawan -t upload -t monitor
   ```
   Nach dem Join folgt der 1. Uplink nach 15 s mit LinkCheck (Gateway-Anzahl + Reserve in dB), danach alle 5 min.
   **PRG-Taste** = sofort senden + LinkCheck (für Reichweitentests, max. alle 30 s; jeder LinkCheck kostet einen
   der 10 TTN-Downlinks pro Tag).

## Feldtest (Abdeckung prüfen, ohne Laptop)

```
pio run -e feldtest -t upload
```

Der Heltec läuft an einer Powerbank (mit „Always-on“-Modus, sonst schaltet sie bei geringem Strom ab).
- Er versucht den Join mit SF12, bei Fehlschlag alle 60 s erneut.
- Nach dem Join schickt er alle 2 min einen Uplink mit LinkCheck.
- Das OLED zeigt `JOIN OK`/`KEIN JOIN`, die Anzahl der Gateways, die Reserve in dB und RSSI/SNR des Downlinks.
- Die PRG-Taste löst sofort eine Messung aus.
- Alles wird in `/feldtest.csv` (LittleFS) protokolliert. Zum Auslesen am PC im seriellen Monitor `d` senden, `c` löscht das Log.

Auch ein fehlgeschlagener Join liefert Daten: In der TTN-Konsole (Live data) steht bei jedem Join-Request,
welche Gateways ihn gehört haben, mit RSSI und SNR. Wichtig: **Den Heltec nicht während eines Joins resetten**,
sonst wird die DevNonce doppelt verwendet und TTN lehnt den nächsten Join ab.

## A/B-Funktest mit zwei Heltecs

`pio run -e p2p_tx -t upload --upload-port COMx` und `pio run -e p2p_rx -t upload --upload-port COMy`:
Senden und Empfangen direkt zwischen den Boards, ohne TTN (869,525 MHz, abwechselnd SF9 und SF12).

## Anderen Windsensor anschließen

`src/config.h` wählt den Sensor (`WIND_SENSOR`). Mittelwert, Böe, Nordabgleich und Funk kennen nur die
Schnittstelle `WindSensor` in `src/sensors/wind_sensor.h`. Für einen neuen Sensor:

1. Klasse mit `begin()` und `read()` in `src/sensors/` anlegen (Vorbild: `davis.h`/`davis.cpp`). `read()` liefert
   Geschwindigkeit in m/s und Richtung in Grad, oder `false`, wenn es noch keinen neuen Wert gibt.
2. Nummer in `config.h` und Zweig in `src/sensors/wind_sensor.cpp` ergänzen.

## Konfiguration

`src/config.h`: Pins, Anemometer-Faktor (`ANEMO_MS_PER_HZ`), R2 der Fahne (`VANE_R2_OHM`, `VANE_ATTEN`), Nordabgleich (`VANE_OFFSET_DEG`),
Sendeintervall. Die Akkuspannung (`VBAT_CTRL_ON`) zeigt bei V3.2-Boards 0 V an. Dann auf `HIGH` stellen.
