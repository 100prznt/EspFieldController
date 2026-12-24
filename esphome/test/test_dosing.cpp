#include "../dosing_controller.h"
#include <cstdio>
#include <cstdlib>
using namespace efc;
static int checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { printf("FEHLER %s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

struct Sim {
  DosingController c;
  Settings s{7.2f, 0.05f, 0.5f, 700, 10, 100, 7.6f, 25, 25, 300, 300, 30, 900, 300};
  Inputs in{true, true, true, true, 7.2f, 720};
  uint32_t now = 0;
  float on[3]{};   // Laufzeit in s
  float cur = 0, longest = 0;
  Pump out = Pump::NONE;
  void run(float sec) {
    for (int i = 0; i < sec * 10; i++) {
      out = c.tick(now, in, s);
      on[(int) out] += 0.1f;
      cur = out == Pump::NONE ? 0 : cur + 0.1f;
      if (cur > longest) longest = cur;
      now += 100;
    }
  }
  bool until(Pump p, float max) { while (max > 0 && out != p) { run(0.1f); max -= 0.1f; } return out == p; }
  float total() { return on[1] + on[2]; }
};

int main() {
  { Sim t; t.run(7200); CHECK(t.total() == 0); CHECK(t.c.status() == Status::IDLE); }
  { // pH vor Chlor, Neustart wartet die Mischpause ab, Impuls proportional
    Sim t; t.in.ph = 7.45f; t.in.orp = 500;
    t.run(899); CHECK(t.total() == 0);
    t.run(60); CHECK(std::fabs(t.on[1] - 15) < 0.3f); CHECK(t.on[2] == 0);
    CHECK(t.c.status() == Status::MIXING);
    t.in.ph = 7.2f; t.run(900); CHECK(std::fabs(t.on[2] - 30) < 0.3f); }
  { // NAN und unplausible Werte
    for (float bad : {NAN, 0.0f, 14.0f, INFINITY}) { Sim t; t.in.ph = bad; t.in.orp = 400; t.run(7200);
      CHECK(t.total() == 0); CHECK(t.c.alarm() == Alarm::SENSOR); }
    for (float bad : {NAN, 0.0f, -500.0f}) { Sim t; t.in.ph = 7.8f; t.in.orp = bad; t.run(7200); CHECK(t.total() == 0); } }
  { // Abbruch im Impuls: Freigabe, Automatik, Sensor, Fuellstand
    for (int k = 0; k < 4; k++) { Sim t; t.in.ph = 8; CHECK(t.until(Pump::PH, 1000)); t.run(5);
      if (k == 0) t.in.release = false;
      if (k == 1) t.in.automatic = false;
      if (k == 2) t.in.ph = NAN;
      if (k == 3) t.in.level_ph = false;
      t.run(0.1f); CHECK(t.out == Pump::NONE);
      float ml = t.c.dosed_24h(Pump::PH); CHECK(ml > 1.9f && ml < 2.4f); // ca. 5 s von 30 s
      t.run(600); CHECK(t.on[1] < 5.5f); } }
  { // Limit: gleitende 24 h werden nie ueberschritten, danach geht es weiter
    Sim t; t.in.ph = 8; t.run(20 * 3600); CHECK(t.on[1] * 25 / 60 <= 300.5f); CHECK(t.on[1] * 25 / 60 > 295);
    CHECK(t.c.alarm() == Alarm::LIMIT_PH); CHECK(t.c.status() == Status::BLOCKED); CHECK(t.longest < 30.2f);
    float before = t.on[1]; t.run(30 * 3600); CHECK(t.on[1] > before); }
  { // Limit ueberlebt Neustart, Impuls ist vorab gebucht
    Sim t; t.in.ph = 8; CHECK(t.until(Pump::PH, 1000)); CHECK(t.c.ledger_dirty());
    CHECK(std::fabs(t.c.dosed_24h(Pump::PH) - 12.5f) < 0.01f);
    Ledger l = t.c.ledger(); Sim u; CHECK(u.c.load(l)); CHECK(u.c.dosed_24h(Pump::PH) > 12);
    l.magic = 1; CHECK(!u.c.load(l)); l = t.c.ledger(); l.ml[0][3] = NAN; CHECK(!u.c.load(l)); }
  { // pH zu hoch und Saeure leer: kein Chlor. Knapp ueber Soll: Chlor erlaubt
    Sim t; t.in.level_ph = false; t.in.orp = 500; t.in.ph = 7.9f; t.run(3600); CHECK(t.total() == 0); CHECK(t.c.alarm() == Alarm::LEVEL_PH);
    t.in.ph = 7.4f; t.run(3600); CHECK(t.on[2] > 0); CHECK(t.on[1] == 0); CHECK(t.c.alarm() == Alarm::LEVEL_PH); }
  { // Handbetrieb: Freigabe noetig, 60 s, kein Doppelstart, zaehlt zum Limit
    Sim t; t.in.automatic = false; t.in.ph = NAN; t.in.release = false; t.run(100);
    t.c.request_manual(Pump::CL); t.run(5); CHECK(t.total() == 0);
    t.in.release = true; t.run(61); t.c.request_manual(Pump::CL); t.run(1); CHECK(t.out == Pump::CL);
    t.c.request_manual(Pump::PH); t.run(100); CHECK(std::fabs(t.on[2] - 60) < 0.3f); CHECK(t.on[1] == 0);
    CHECK(std::fabs(t.c.dosed_24h(Pump::CL) - 25) < 0.1f); }
  { Sim t; t.in.ph = 8; CHECK(t.until(Pump::PH, 1000)); t.c.abort(t.now); t.run(60); CHECK(t.out == Pump::NONE); CHECK(t.on[1] < 0.3f); }
  { Sim t; t.in.ph = 8; CHECK(t.until(Pump::PH, 1000)); t.s.rate_ph = NAN; t.run(1); CHECK(t.out == Pump::NONE); CHECK(t.c.alarm() == Alarm::CONFIG); }
  { Sim t; t.in.ph = 8; t.c.set_storage_fault(); t.run(3600); CHECK(t.total() == 0); }
  { // millis()-Ueberlauf mitten im Betrieb
    Sim t; t.now = 0xFFFFFFFFu - 910000u; t.in.ph = 8; t.run(4000); CHECK(t.longest < 30.2f); CHECK(t.on[1] > 90 && t.on[1] < 151); }
  { // Wackelige Freigabe: nie dosieren
    Sim t; t.in.ph = 8; for (int i = 0; i < 200; i++) { t.in.release = i % 2; t.run(60); } CHECK(t.total() == 0); }
  printf("Dosierlogik: %d Pruefungen OK\n", checks);
}
