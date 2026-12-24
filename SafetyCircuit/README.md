# Safety Circuit

Firmware für den ATtiny25 (D500) auf dem ESP Field Controller. Er sitzt zwischen ESP und Relais und schaltet unabhängig vom ESP ab.

> :warning: Schwefelsäure und Natriumhypochlorit bilden zusammen Chlorgas. Die Schaltung ist keine zertifizierte Sicherheitssteuerung und erkennt keine verklebten Relaiskontakte.

## Funktionen
| Funktion | Wert | Konstante in `safety_logic.h` |
|----------|------|-----------|
| Watchdog: ESP muss GPIO8 laufend umschalten | max. 2 s Pause | `WDT_TIMEOUT_MS` |
| Maximale Einschaltdauer | 75 s | `MAX_ON_S` |
| Verriegelung: beide angefordert = beide aus | an | `INTERLOCK` |
| Umschaltzeit zwischen den Kanälen und nach Reset | 30 s | `CHANGEOVER_S` |
| Mindestpause desselben Kanals | 5 s | `MIN_OFF_S` |
| Laufzeitkonto je Kanal | 180 s, Abbau 10x langsamer | `BUDGET_S`, `BUDGET_DRAIN` |

Eine abgelehnte oder abgebrochene Anforderung wird nicht nachgeholt. Der ESP muss sie erst zurücknehmen und neu stellen. Der ESP erhält keine Rückmeldung und bucht die Menge trotzdem, dosiert wird also höchstens zu wenig.

Die Werte passen zur Pool-Dosierung. Für andere Anwendungen (z. B. Dauerbetrieb eines Relais) anpassen.

## Externe Freigabe
Die Freigabe liegt auf PB5, dem Reset-Pin. Ohne Freigabe steht der ATtiny im Reset, seine Ausgänge sind hochohmig und die 47K an den Gates halten die Relais aus.

* **`RSTDISBL` niemals programmieren.** Sonst wirkt die Freigabe nicht mehr und ISP ist nicht mehr möglich.
* Mit Freigabe muss an PB5 ein sicherer High-Pegel anliegen (mindestens 3,0 V bei 3,3 V Versorgung), bitte nachmessen.

## Flashen
Auf der Platine gibt es keinen ISP-Anschluss, und die ISP-Pins hängen am ESP und an den Relaistreibern. Den ATtiny daher **vor dem Einlöten** programmieren.
```
make            # benötigt gcc-avr, avr-libc
make fuses      # einmalig, benötigt avrdude
make flash PROGRAMMER=usbasp
```

## Nachrüsten
1. **X512 und X522 entfernen.** Bleiben sie drin, umgeht der ESP den ATtiny.
2. Programmierten ATtiny25 als D500 bestücken.
3. Freigabe an X501 anschließen (bei potentialfreiem Kontakt X502 brücken, siehe [Klemmenbelegung](../README.md#klemmenbelegung)).
4. Ohne Chemie prüfen: Freigabe trennen, ESP im Reset halten und Einschaltdauer überschreiten. Das Relais muss jedes Mal abfallen.

## Test
`make test` lässt die fertige Firmware in [simavr](https://github.com/buserror/simavr) laufen (benötigt `libsimavr-dev`, `libelf-dev`).
