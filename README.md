![CAD rendering EspFieldController PCB](docu/efc_pcb_rendering_topview_cropped.png)

# ESP Field Controller
Modular aufgebauter Hardware-Controller für den Betrieb mit ESPHome.

Mit dem **ESP Field Controller** möchte ich eine Hardwarebasis für den Einsatz von ESPHome im "Außenbereich", also zumindest außerhalb von Wohnräumen, schaffen. Eine wichtige Anforderung ist hier die [Schutzart](https://de.wikipedia.org/wiki/Schutzart). Daher wird der Controller in einem entsprechend klassifizierten Gehäuse montiert und verfügt auch über ein eigenes Netzteil. Basisfunktionalität, welche sehr oft benötigt wird, bringt der Controller selber mit. Für Anwendungen, welche etwas speziellere Features benötigen, lässt sich der Controller modular erweitern.

> :warning: **Lebensgefahr durch 230 V.** Netzklemmen, Relais und Teile der Platine führen Netzspannung. Anschluss nur durch Fachkundige, im geschlossenen Gehäuse und spannungsfrei. Auf der Platine ist **keine Sicherung** vorhanden, eine passende Vorsicherung (max. 10 A) ist extern vorzusehen.

## Inhalt
| | |
|---|---|
| Controller | [Schaltplan](Schematics_EspFieldController.pdf), [Stückliste](BOM_EspFieldController.csv), [Klemmenbelegung](#klemmenbelegung) |
| Water Analytic Riser | [Beschreibung](WaterAnalyticRiser), [Schaltplan](WaterAnalyticRiser/Schematics_WaterAnalyticRiser.pdf), [Stückliste](WaterAnalyticRiser/BOM_WaterAnalyticRiser.csv) |
| Load Cell Riser | [Beschreibung](LoadCellRiser) |
| Software | [ESPHome-Konfiguration](esphome) inkl. Pool-Dosierung, [Firmware der Safety Circuit](SafetyCircuit) (ATtiny25) |

## Projektstatus
Die erste PCB-Revision (V1) ist aufgebaut. ESPHome-Konfiguration und Safety-Circuit-Firmware sind erstellt und simuliert. Auf der Hardware getestet sind bisher (Versorgung über USB, ohne ATtiny): WLAN, Taster, Analogeingang und die Ansteuerung beider Relais. Offen sind digitale Eingänge, 1-Wire, Netzteil, WAR und Safety Circuit. Hier ein **EspFieldController** mit gebrückter *Safety Circuit* und [WaterAnalyticRiser](WaterAnalyticRiser) *(WAR)*.

![Aufgebauter EspFieldController mit Water Analytic Riser](WaterAnalyticRiser/docu/IMG_4409.jpg)

> :warning: Auf den Fotos ist ein Netzteil TMF 101**24** (24 V) zu sehen. Inzwischen ist der vorgesehene **TMF 10105 (5 V)** bestückt. Mit 24 V werden Controller und Riser beschädigt.

## Basisfunktionen

### Netzteil
* 230 VAC Netzklemme
* Versorgung von Arduino Nano ESP32 und Peripherie
* 5 VDC (VIN), Traco TMF 10105
* Arduino empfiehlt für VIN 6–21 V. Der Spannungsregler auf dem Nano (MP2322) ist für 3–22 V ausgelegt, 5 V reichen ihm also aus
* Auf dem 5-V-Netz ist kein Kondensator vorgesehen. Bricht die Spannung beim Senden über WLAN ein (Neustarts mit „Brownout“ im Log), einen **Elko 220–470 µF, mindestens 10 V** zwischen VIN und GND nahe am Nano nachrüsten (Polung beachten)
* Zum Testen ohne 230 V reicht USB am Nano: Am 5-V-Netz liegen dann ca. 4,8 V an (gemessen an X431, ohne Riser)
#### Auf Arduino Nano ESP32
* Schutzdiode zwischen USB und VIN
* 3,3 VDC über Schaltregler (MP2322)

### Eingänge
* 2 digitale Eingänge, per Optokoppler isoliert (Spannung kann über Widerstandsnetzwerk individuell festgelegt werden)
* 1 digitaler Freigabeeingang für Safety Circuit, per Optokoppler isoliert (Spannung kann über Widerstandsnetzwerk individuell festgelegt werden)
* 1 analoger Eingang (Spannungsbereich kann über Widerstandsnetzwerk individuell festgelegt werden)
* 1 Taster

### Ausgänge

#### Relais
* 2 unabhängige Kanäle
* 230 VAC 10 A (einpolig, Summenstrom nicht über 10 A)
* 230 VAC Eingang über Netzklemme, L, N, PE (welche auch das Netzteil versorgt)
* Ausgangsklemmen inkl. N und PE
##### Safety Circuit
* Optional per eigenen Controller (alternativ per 0R gebrückt)
* ATtiny25 (SOIC)
* Softwarefunktionen
  * Überwachung des ESP per Watchdog
  * Externe Freigabe per Enable Eingang (isoliert)
  * Verriegelung der Kanäle (inkl. Definition von Umschaltzeiten)
 
###### Pinning
| Pin | Port | ATtiny25                               | Funktion    |
|-----|------|----------------------------------------|-------------|
| 1   | PB5  | PCINT5/RESET/ADC0/dW                   | Ext. Enable |
| 2   | PB3  | PCINT3/XTAL1/CLKI/OC1B/ADC3            | Ch1 Enable  |
| 3   | PB4  | PCINT4/XTAL2/CLKO/OC1B/ADC2            | Ch2 Enable  |
| 4   | GND  |                                        |             |
| 5   | PB0  | MOSI/DI/SDA/AIN0/OC0A/OC1A/AREF/PCINT0 | Watchdog    |
| 6   | PB1  | MISO/DO/AIN1/OC0B/OC1A/PCINT1          | Ch2 Out     |
| 7   | PB2  | SCK/USCK/SCL/ADC1/T0/INT0/PCINT2       | Ch1 Out     |
| 8   | VCC  |                                        |             |

### Klemmenbelegung
| Anschluss | Pin 1 | Pin 2 | Pin 3 | Funktion |
|-----------|-------|-------|-------|----------|
| X201 | L | PE | N | Netz 230 VAC |
| X511 | L geschaltet | PE | N | Relais 1 |
| X521 | L geschaltet | PE | N | Relais 2 |
| X411 | LED + | +5 V | LED − | Digitaler Eingang 1 (GPIO13) |
| X421 | LED + | +5 V | LED − | Digitaler Eingang 2 (GPIO14) |
| X501 | LED + | +5 V | LED − | Freigabe (GPIO7, Safety Circuit) |
| X431 | +5 V | Signal | GND | Analoger Eingang (GPIO17) |
| X611, X621, X631 | +3,3 V | Data | GND | 1-Wire (GPIO5) |

#### Isolierte Eingänge beschalten
* **Potentialfreier Kontakt:** Kontakt zwischen Pin 1 und 2, zusätzlich muss Pin 3 an GND liegen. Dafür die Brücke X412 (Eingang 1), X422 (Eingang 2) bzw. X502 (Freigabe) mit 0R bestücken. Laut Stückliste sind sie nicht bestückt. Ohne diese Verbindung schaltet der Eingang nie. Der Eingang ist so **nicht mehr isoliert**.
* **Externe Spannung (isoliert):** an Pin 1 (+) und Pin 3 (−), Brücke offen, Pin 2 frei.
* Die Vorwiderstände R411, R421 (500R) und R502 (220R) sind für 5 V ausgelegt. Für andere Spannungen: `R = (U − 1,2 V) / I` mit ca. 7 mA für die Eingänge und ca. 17 mA für die Freigabe. Bei 12 V und 24 V die Verlustleistung `(U − 1,2 V) · I` beachten, sie ist für die Bauform 0603 zu hoch. Dann einen externen Vorwiderstand verwenden.

#### Analoger Eingang
Teiler 10K/10K (R431/R432), messbar sind ca. 0–6 V.

#### Brücken
| Brücke | Funktion |
|--------|----------|
| X412, X422, X502 | Pin 3 des Eingangs an GND (siehe oben) |
| X512, X522 | Relais direkt vom ESP. **Nur ohne ATtiny bestücken**, sonst ist die Safety Circuit umgangen |

#### X101 (Programmierung)
| Pin | Funktion | Pin | Funktion |
|-----|----------|-----|----------|
| 1 | +5 V | 2 | TX0 (GPIO43) |
| 3 | B0 (GPIO46) | 4 | RX0 (GPIO44) |
| 5 | B1 (GPIO0) | 6 | RST |
| 7 | GND | 8 | GND |

> :warning: Vor dem Brücken die Lage von Pin 1 bestimmen, sie ist leicht zu verwechseln. Vom falschen Ende gezählt verbindet die Brücke +5 V mit B0 (GPIO46, nur 3,3 V zulässig). Bei abgezogenem USB auf Durchgang messen: Pin 5 gegen `B1` und Pin 7 gegen `GND` am Nano.

### 1-Wire
* 3 Stecker auf einem Bus (2,54 mm Stiftleiste)

## Riser
Zur modularen Erweiterung können an den _EspFieldController_ bis zu zwei _Riser Boards_ angeschlossen werden.
* [WAR - Water Analytic Riser](/WaterAnalyticRiser)
* [LCR - Load Cell Riser](/LoadCellRiser)

### Riser-Ports

#### Pinning Micro-Match
| Pin |       | Funktion | GPIO   |
|-----|-------|----------|--------|
| 1  | Supply | +5 V     |        |
| 2  | Supply | +3.3 V   |        |
| 3  | IO     | EXT1_IO1 |        |
| 4  | IO     | EXT1_IO2 |        |
| 5  | I2C    | SDA      | GPIO11 |
| 6  | I2C    | SCL      | GPIO12 |
| 7  | 1-Wire | Data     | GPIO5  |
| 8  |        | GND      |        |

### ESP Board
* Arduino Nano ESP32 (NORA-W106-10B [ESP32-S3])
* Alternative (low-cost) Boards per individueller PCB (mapping auf Nano Footprint) 

#### Pinning
![Pinning Arduino Nano ESP32](docu/arduino_nano_esp32_pinning.png)

## GPIO Zuordnung
| GPIO | Funktion             | Funktionseinheit | Beschreibung |
|------|----------------------|------------------|--------------|
| 0    | LED green            |                  |              |
| 1    |                      | EXT1             |              |
| 2    |                      | EXT1             |              |
| 3    |                      | EXT2             |              |
| 4    |                      | EXT2             |              |
| 5    |                      | 1-Wire           |              |
| 6    |                      | Taster           | S101, aktiv low |
| 7    |                      | Relais           | IN EN        |
| 8    |                      | Relais           | OUT Watchdog |
| 9    |                      | Relais           | OUT CH1      |
| 10   |                      | Relais           | OUT CH2      |
| 11   | I2C SDA              | EXT1 u. EXT2     |              |
| 12   | I2C SCL              | EXT1 u. EXT2     |              |
| 13   |                      | Eingang          | DI1 (X411)   |
| 14   |                      | Eingang          | DI2 (X421)   |
| 17   |                      | Analogeingang    | X431         |
| 18   |                      |                  |              |
| 21   |                      |                  |              |
| 38   | SPI COPI             |                  |              |
| 43   | UART TX0             |                  |              |
| 44   | UART RX0             |                  |              |
| 45   | LED blue             |                  |              |
| 46   | LED red              |                  |              |
| 47   | SPI CIPO             |                  |              |
| 48   | SPI SCK; LED_BUILTIN |                  |              |

#### Standardpins
| ~D | GPIO | I2C | SPI         |
|----|------|-----|-------------|
| 21 | 11   | SDA |             |
| 22 | 12   | SCL |             |
| 10 | 21   |     | CS          |
| 11 | 38   |     | COPI (MOSI) |
| 12 | 47   |     | CIPO (MISO) |
| 13 | 48   |     | SCK         |

![CAD-Ansicht EspFieldController PCB](docu/efc_pcb_cad_iso.png)

## Feature Request (next version)
* I2C Pull-ups (4K7 an SDA und SCL)
* Elko am 5-V-Netz (220–470 µF)
* Relais überwachen
  - Stromüberwachung
  - Sicherheitsrelais
* Rückmeldung Safety Circuit an ESP

## TODOs
* 230 V Verdrahtung in Box nicht in Übereinstimmung mit SK2 (nur Basisisolation zwischen 230 V und SELV)
* Einbaustecker nutzen welche direkt auf die PCB montiert sind?
