// Logik der Safety Circuit, ohne AVR-Abhaengigkeiten (Aufruf alle 10 ms).
#pragma once
#include <stdbool.h>
#include <stdint.h>

// ---- Einstellungen ---------------------------------------------------------
// Der interne RC-Oszillator hat bis zu 10 % Toleranz, Zeiten entsprechend waehlen.
#ifndef INTERLOCK
#define INTERLOCK 1            // 1: nie beide Kanaele gleichzeitig (Chlorgas!)
#endif
#define MAX_ON_S 75            // laengste Einschaltdauer (ESP: max. 60 s)
#define CHANGEOVER_S 30        // Umschaltzeit zwischen den Kanaelen, auch nach Reset
#define MIN_OFF_S 5            // Mindestpause desselben Kanals
#define BUDGET_S 180           // Laufzeitkonto je Kanal ...
#define BUDGET_DRAIN 10        // ... baut sich 10x langsamer ab als es sich fuellt
#define WDT_TIMEOUT_MS 2000    // laengste Pause zwischen zwei Watchdog-Flanken
#define WDT_MIN_EDGE_MS 50     // schnellere Flanken gelten als Stoerung
#define WDT_GOOD_EDGES 5       // so viele gueltige Flanken bis zur Freigabe
// ----------------------------------------------------------------------------

#define TICK_MS 10
#define TICKS_PER_S (1000 / TICK_MS)
#define DEBOUNCE_TICKS 3

typedef struct {
  // Laufzeitkonten in 0,1 s, ueberleben einen Reset (.noinit), mit Komplement gesichert
  uint16_t used[2];
  uint16_t used_inv[2];
} safety_budget_t;

typedef struct {
  uint8_t request_count[2];
  bool request[2];
  bool armed[2];               // Anforderung war seit letzter Sperre einmal aus
  bool on[2];
  uint16_t state_ticks[2];     // Zeit im aktuellen Zustand (gesaettigt)
  uint8_t deci, drain;
  bool wd_level;
  uint8_t wd_age, wd_edges;    // wd_age in Ticks, gesaettigt
} safety_t;

#define BUDGET_MAX (BUDGET_S * 10U)

static inline void safety_init(safety_t *s, safety_budget_t *b, bool power_on, bool wd_level) {
  *s = (safety_t){0};
  s->wd_level = wd_level;
  for (uint8_t i = 0; i < 2; i++) {
    if (b->used[i] != (uint16_t) ~b->used_inv[i] || b->used[i] > BUDGET_MAX)
      b->used[i] = power_on ? 0 : BUDGET_MAX;   // unklarer Stand: Konto gilt als voll
    b->used_inv[i] = ~b->used[i];
  }
}

static inline bool safety_watchdog(safety_t *s, bool level) {
  if (s->wd_age < 255)
    s->wd_age++;
  if (level != s->wd_level) {
    s->wd_level = level;
    if (s->wd_age < WDT_MIN_EDGE_MS / TICK_MS)
      s->wd_edges = 0;
    else if (s->wd_edges < WDT_GOOD_EDGES)
      s->wd_edges++;
    s->wd_age = 0;
  }
  if (s->wd_age >= WDT_TIMEOUT_MS / TICK_MS)
    s->wd_edges = 0;
  return s->wd_edges >= WDT_GOOD_EDGES;
}

// en1/en2: Anforderung vom ESP, wd: Pegel der Watchdog-Leitung. Ergebnis in s->on[].
static inline void safety_tick(safety_t *s, safety_budget_t *b, bool en1, bool en2, bool wd) {
  const bool en[2] = {en1, en2};
  const bool alive = safety_watchdog(s, wd);

  for (uint8_t i = 0; i < 2; i++) {
    if (en[i] == s->request[i]) {
      s->request_count[i] = 0;
    } else if (++s->request_count[i] >= DEBOUNCE_TICKS) {
      s->request[i] = en[i];
      s->request_count[i] = 0;
    }
    if (!s->request[i])
      s->armed[i] = alive;     // nur scharf, wenn "aus" bei laufendem ESP gesehen wurde
  }

  const bool conflict = INTERLOCK && s->request[0] && s->request[1];
  for (uint8_t i = 0; i < 2; i++) {
    const uint8_t o = 1 - i;
    bool ok = s->request[i] && s->armed[i] && alive && !conflict && b->used[i] < BUDGET_MAX;
    if (s->on[i]) {
      ok = ok && s->state_ticks[i] < MAX_ON_S * TICKS_PER_S;
    } else if (ok) {
      ok = s->state_ticks[i] >= MIN_OFF_S * TICKS_PER_S;
      if (INTERLOCK)
        ok = ok && !s->on[o] && s->state_ticks[o] >= CHANGEOVER_S * TICKS_PER_S;
    }
    if (ok != s->on[i]) {
      s->on[i] = ok;
      s->state_ticks[i] = 0;
    } else if (s->state_ticks[i] < UINT16_MAX) {
      s->state_ticks[i]++;
    }
    // Abgelehnte oder abgebrochene Anforderung: erst nach "aus" wieder moeglich
    if (s->request[i] && !ok)
      s->armed[i] = false;
  }

  if (++s->deci >= TICKS_PER_S / 10) {
    s->deci = 0;
    const bool drain = ++s->drain >= BUDGET_DRAIN;
    if (drain)
      s->drain = 0;
    for (uint8_t i = 0; i < 2; i++) {
      uint16_t u = b->used[i];
      if (s->on[i]) {
        if (u < BUDGET_MAX)
          u++;
      } else if (drain && u > 0) {
        u--;
      }
      b->used[i] = u;
      b->used_inv[i] = ~u;
    }
  }
}
