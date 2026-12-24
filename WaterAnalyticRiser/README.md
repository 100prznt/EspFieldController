# Water Analytic Riser :sweat_drops:

Erweitert den [ESP Field Controller](../) um zwei EZO Circuit Sockel, welche die entsprechenden Module von Atlas Scientific aufnehmen können.

![Zusammenbau im Spelsberg Gehäuse](docu/war_assembly.png)
_Der Water Analytic Riser findet zusammen mit dem ESP Field Controller im Spelsberg Industriegehäuse Platz._

![Aufgebauter EspFieldController mit Water Analytic Riser](docu/IMG_4408.jpg)

## Unterlagen
* [Schaltplan](Schematics_WaterAnalyticRiser.pdf)
* [Stückliste](BOM_WaterAnalyticRiser.csv)
* [IsoCover (STL)](IsoCover.stl)
* [ESPHome-Konfiguration und Inbetriebnahme](../esphome)

## Anwendung

Die Idee hinter dem __Water Analytic Riser__ ist der Aufbau einer automatischen Pool-Dosiersteuerung. Hierzu ist es erforderlich, den __pH-Wert__ sowie das __Redoxpotential__ (ORP) messtechnisch zu erfassen und entsprechende __Dosierpumpen__ für Schwefelsäure (pH Senker) bzw. Natriumhypochlorit (Chlor) anzusteuern.
Über die ESPHome Konfiguration kann eine einfache Regelung eingerichtet werden, sodass die Dosierung der Chemie automatisch erfolgt und auch keine Host-Verbindung (Verbindung zu Home Assistant) erforderlich ist. Die entsprechenden Vorgabe- und Einstellwerte werden über Home Assistant konfiguriert und die Messwerte überwacht.

> :warning: Schwefelsäure und Natriumhypochlorit bilden zusammen giftiges **Chlorgas**. Beide Dosierungen gegeneinander verriegeln und Chemie erst mit bestückter [Safety Circuit](../SafetyCircuit) anschließen.

### Externe Hardware
* pH Elektrode
* Redox Elektrode
* Temperaturfühler (DS18B20) :link:
* Dosierpumpe für pH Senker :link:
* Dosierpumpe für Chlor :link:

:link: Anschluss am __ESP Field Controller__

## Funktionen

Um eine Potentialverschiebung an den eingesetzten Messelektroden zu vermeiden, ist sowohl die Versorgungsspannung als auch der I2C Bus für jedes EZO Circuit isoliert ausgeführt. Die herausgeführten Elektrodenanschlüsse sind somit gegeneinander und gegen den ESP Field Controller isoliert, sowohl auf der Messleitung als auch auf der zugehörigen Masse.

* Isolierte Versorgungsspannung je EZO Sockel
* Isolierter I2C Bus je EZO Sockel

### EZO Module
Beide Sockel sind gleichwertig, unterschieden werden die Module über die I2C-Adresse. In Schaltplan und Stückliste heißen beide „pH Circuit“, eingesetzt werden ein pH- und ein ORP-Modul.

| Modul | I2C-Adresse |
|-------|-------------|
| EZO pH | 99 (0x63) |
| EZO ORP | 98 (0x62) |

Die Module werden im UART-Modus ausgeliefert und müssen **vor dem Einstecken** auf I2C umgestellt werden.

## Feature Request

* 1-Wire Stecker für DS18B20
* I2C Pull-ups auf der nicht isolierten Seite
* Taster für Kalibrierung
* Linear geregelte Spannungsversorgung (low noise)
* Versorgungsspannung schaltbar (stand-by)
