# Windstation Kollund – Prototyp

Heltec WiFi LoRa 32 V3 (HTIT-WB32LAF) liest ein Reed-Anemometer und eine Windfahne (Widerstandsnetz)
aus und sendet Minutenwerte per LoRaWAN an TTN.

![Verdrahtung](docs/verdrahtung.png)

## Reihenfolge

1. **Sensor ausmessen** (Multimeter, Ohm): Welches Aderpaar springt beim Drehen der Schalen zwischen 0 Ω und offen
   (= Anemometer), welches ändert den Widerstand beim Drehen der Fahne (= Windfahne)? Notiere je Stellung den Wert.
2. **Verdrahten** wie in der Skizze: Anemometer an GPIO6, Windfahne an GPIO7, je 10 kΩ nach 3V3, 100 nF an GPIO6.
3. **Sensortest ohne Funk:**
   ```
   pio run -e sensortest -t upload -t monitor
   ```
   Pro Sekunde kommt eine Zeile `Pulse/s | Hz | m/s | Böe | Fahne mV | Index | Abw. mV | Richtung`.
   - Schalen drehen: Pulse zählen hoch. Eine Umdrehung = 1 Puls (Misol) bzw. so viele, wie der Reed schaltet.
   - Fahne langsam in alle 16 Richtungen drehen: `Abw. mV` sollte klein sein (< 50). Ist es groß, passt die
     Tabelle in `src/wind.cpp` nicht. Dann die gemessenen mV bzw. Widerstände eintragen.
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

## Konfiguration

`src/config.h`: Pins, Anemometer-Faktor (`ANEMO_MS_PER_HZ`), Pull-up, Nordabgleich (`VANE_OFFSET_DEG`),
Sendeintervall. Die Akkuspannung (`VBAT_CTRL_ON`) zeigt bei V3.2-Boards 0 V an. Dann auf `HIGH` stellen.
