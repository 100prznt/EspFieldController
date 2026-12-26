# ESPHome-Konfiguration

| Datei | Inhalt |
|-------|--------|
| `efc-pool.yaml` | Einstiegspunkt: Controller + WAR + Dosierung |
| `efc-test.yaml` | Inbetriebnahme: nur der Controller, Relais direkt schaltbar. **Nur ohne Pumpen verwenden** |
| `efc-base.yaml` | Grundfunktionen des ESP Field Controllers (für jede Anwendung) |
| `riser-war.yaml` | EZO pH, EZO ORP, DS18B20 |
| `pool-dosing.yaml` | Bedienelemente und Anbindung der Dosierlogik |
| `dosing_controller.h` | Dosierlogik, unabhängig von ESPHome |
| `dosing_storage.h` | Speichert die Dosiermengen im Flash |

## Installation
1. `secrets.yaml.example` nach `secrets.yaml` kopieren und ausfüllen.
2. `esphome run efc-pool.yaml`

Beim ersten Flashen eines Arduino Nano ESP32 per USB den Bootloader starten: **X101 Pin 5 und 7 brücken** (B1 nach GND, [Lage der Pins vorher durchmessen](../README.md#x101-programmierung)), Reset drücken oder USB neu anstecken, Brücke entfernen. Im Bootloader meldet sich der Nano mit der USB-Kennung `303A:1001` (Arduino-Firmware: `2341:0070`), der COM-Port ändert sich dabei. Nach dem Flashen USB einmal ab- und wieder anstecken, damit ESPHome startet. Danach sind Updates per OTA möglich.

### Windows
* ESPHome aus PowerShell starten, nicht aus Git Bash. Der ESP-IDF-Installer unterstützt MSys/MinGW nicht.
* Pfade dürfen keine Leerzeichen enthalten. Enthält der Benutzerordner eines, vorher ein anderes Verzeichnis für die Werkzeuge setzen:
  ```powershell
  $env:PLATFORMIO_CORE_DIR = 'D:\esphome-platformio'
  ```

## Klemmenbelegung
| Anschluss | Funktion |
|-----------|----------|
| X501 | Freigabe: Umwälzung läuft / Strömungswächter. **Ohne Freigabe keine Dosierung.** Kontakt zwischen Pin 1 und 2, zusätzlich X502 brücken. |
| X411 / X421 | Füllstand pH-Senker / Chlor, geschlossen = voll (nur mit `use_level: "true"`). Kontakt zwischen Pin 1 und 2, zusätzlich X412 / X422 brücken. |
| X511 (Relais 1) | Dosierpumpe pH-Senker |
| X521 (Relais 2) | Dosierpumpe Chlor |
| X611–X631 | DS18B20 Wassertemperatur |
| S101 | Automatik aus, Pumpen stoppen |

Details zu Pins, Brücken und externen Spannungen: [Klemmenbelegung](../README.md#klemmenbelegung)

## Dosierung
* Impulslänge proportional zur Abweichung, danach Mischpause.
* pH hat Vorrang. Oberhalb von „Chlor nur bis pH“ wird kein Chlor dosiert.
* Gesperrt wird bei fehlender Freigabe, fehlenden oder unplausiblen Messwerten (nach 60 s ohne neuen Wert) und erreichtem 24-h-Limit.
* Freigabe und Messwerte müssen 5 min stabil sein. Ein Neustart zählt wie ein Dosierimpuls, es folgt also eine volle Mischpause.
* Das 24-h-Limit gleitet und übersteht einen Neustart. Zeit ohne Strom zählt dabei nicht mit.
* Home Assistant ist nur zum Bedienen nötig, geregelt wird auf dem ESP.

Eine abgezogene oder defekte Elektrode liefert oft noch plausible Werte und wird **nicht** sicher erkannt. Dann begrenzt nur das 24-h-Limit die Menge.

## Inbetriebnahme
1. Netzteil T200 prüfen: es muss der TMF 10105 (5 V) bestückt sein.
2. EZO-Module **vor dem Einstecken** auf I2C umstellen (Auslieferung: UART), Adressen 99 (pH) und 98 (ORP).
3. Je 4K7 von SDA und SCL nach 3,3 V nachrüsten, auf der Controllerseite sind keine Pull-ups bestückt.
4. Nur messen: in `efc-pool.yaml` die Zeile `dosing:` auskommentieren.
5. Dosierung einbinden, Automatik aus. pH kalibrieren (7, 4, 10), dann Redox mit dem Wert der Pufferlösung.
6. Pumpen **mit Wasser** auslitern: „Pumpe … 60 s“, Menge im Messbecher = Pumpenleistung in ml/min.
7. 24-h-Limits passend zu Beckenvolumen und Chemie setzen. Die Startwerte (100 ml) sind nur Platzhalter.
8. Automatik zunächst mit Wasser statt Chemie laufen lassen.
9. Chemie erst mit bestückter [Safety Circuit](../SafetyCircuit) anschließen.

### Fehlersuche beim ersten Start
* **„Freigabe“ bleibt aus:** Pin 3 von X501 liegt nicht an GND, Brücke X502 prüfen.
* **I2C-Scan im Log:** Beim Start müssen `0x62` (ORP) und `0x63` (pH) erscheinen.
  * Beide fehlen: zuerst die Pull-ups an SDA und SCL prüfen.
  * Eins fehlt: das Modul steht vermutlich noch auf UART. LED am EZO-Modul: grün = UART, blau = I2C.
* **Neustarts mit „Brownout“ im Log:** Spannung an VIN (mindestens ca. 4,8 V) und 3V3 messen, bei Einbrüchen einen [Elko nachrüsten](../README.md#netzteil).
* **Versorgung über USB:** Der WAR braucht 5 V. Über USB liegen am 5-V-Netz ca. 4,8 V an (gemessen ohne WAR). Mit WAR nachmessen, reicht es nicht, wird das Netzteil benötigt.
* :warning: Mit angeschlossenem Netzteil liegen an den Klemmen und Relais 230 V an.
* Dosierpumpen und Chemie bleiben beim ersten Test abgeklemmt.

## Test
```
g++ -std=c++17 -Wall -o /tmp/test_dosing test/test_dosing.cpp && /tmp/test_dosing
```
