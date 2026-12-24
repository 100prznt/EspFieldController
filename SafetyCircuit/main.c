// Safety Circuit des EspFieldController (D500, ATtiny25, 1 MHz intern)
//
// PB5/RESET  externe Freigabe: ohne Freigabe steht der Controller im Reset,
//            die Ausgaenge sind hochohmig und R511/R521 halten die Relais aus.
//            RSTDISBL darf deshalb NICHT programmiert werden.
#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/wdt.h>
#include "safety_logic.h"

#define PIN_WATCHDOG PB0
#define PIN_CH2_OUT PB1
#define PIN_CH1_OUT PB2
#define PIN_CH1_EN PB3
#define PIN_CH2_EN PB4

static uint8_t reset_cause __attribute__((section(".noinit")));
static safety_budget_t budget __attribute__((section(".noinit")));
static safety_t safety;

// Watchdog bleibt nach einem Watchdog-Reset aktiv, deshalb so frueh wie moeglich behandeln
void early_init(void) __attribute__((naked, used, section(".init3")));
void early_init(void) {
  reset_cause = MCUSR;
  MCUSR = 0;
  wdt_disable();
}

int main(void) {
  PORTB = 0;
  DDRB = _BV(PIN_CH1_OUT) | _BV(PIN_CH2_OUT);
  PORTB = _BV(PIN_WATCHDOG);   // Pull-up: ein ESP im Reset erzeugt so keine Flanken
  ACSR = _BV(ACD);
  wdt_enable(WDTO_250MS);

  TCCR0A = _BV(WGM01);         // CTC, 1 MHz / 64 / 156 = 100,2 Hz
  TCCR0B = _BV(CS01) | _BV(CS00);
  OCR0A = 155;

  safety_init(&safety, &budget, reset_cause & _BV(PORF), PINB & _BV(PIN_WATCHDOG));

  for (;;) {
    while (!(TIFR & _BV(OCF0A)))
      ;
    TIFR = _BV(OCF0A);
    wdt_reset();

    const uint8_t in = PINB;
    safety_tick(&safety, &budget, in & _BV(PIN_CH1_EN), in & _BV(PIN_CH2_EN), in & _BV(PIN_WATCHDOG));

    uint8_t out = _BV(PIN_WATCHDOG);
    if (safety.on[0])
      out |= _BV(PIN_CH1_OUT);
    if (safety.on[1])
      out |= _BV(PIN_CH2_OUT);
    PORTB = out;
    DDRB = _BV(PIN_CH1_OUT) | _BV(PIN_CH2_OUT);
  }
}
