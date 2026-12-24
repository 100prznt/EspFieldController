// Dosierlogik fuer den EspFieldController mit WaterAnalyticRiser.
// Bewusst ohne ESPHome-Abhaengigkeiten, damit sie am PC testbar ist (siehe test/).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace efc {

enum class Pump : uint8_t { NONE = 0, PH = 1, CL = 2 };

enum class Status : uint8_t {
  OFF, NO_RELEASE, SENSOR_FAULT, SETTLING, MIXING, IDLE, BLOCKED,
  DOSING_PH, DOSING_CL, MANUAL_PH, MANUAL_CL, CONFIG_FAULT, STORAGE_FAULT,
};

enum class Alarm : uint8_t { NONE, SENSOR, LIMIT_PH, LIMIT_CL, LEVEL_PH, LEVEL_CL, PH_TOO_HIGH, CONFIG, STORAGE };

struct Settings {
  float ph_set, ph_deadband, ph_band;     // Sollwert, Totband, Proportionalband (volle Impulslaenge)
  float orp_set, orp_deadband, orp_band;  // mV
  float cl_ph_max;                        // darueber kein Chlor (Redox nicht aussagekraeftig)
  float rate_ph, rate_cl;                 // Pumpenleistung ml/min
  float limit_ph, limit_cl;               // ml in 24 h (gleitend)
  float pulse_max_s;                      // laengster Dosierimpuls
  float mix_pause_s;                      // Pause nach jedem Impuls
  float settle_s;                         // Freigabe und Messwerte muessen so lange stabil sein
};

struct Inputs {
  bool automatic;
  bool release;            // Umwaelzung laeuft
  bool level_ph, level_cl; // Gebinde gefuellt
  float ph, orp;           // NAN = ungueltig
};

// Dosiermengen je Stunde. 25 Faecher decken immer mindestens volle 24 h ab.
struct Ledger {
  static constexpr uint32_t MAGIC = 0xEFC00001;
  static constexpr uint8_t SLOTS = 25;
  uint32_t magic{MAGIC};
  uint32_t pos{0};
  float ml[2][SLOTS]{};

  bool valid() const {
    if (magic != MAGIC || pos >= SLOTS)
      return false;
    for (const auto &row : ml)
      for (float v : row)
        if (!std::isfinite(v) || v < 0)
          return false;
    return true;
  }
  float sum(int ch) const {
    float s = 0;
    for (float v : ml[ch])
      s += v;
    return s;
  }
};

class DosingController {
 public:
  static constexpr float MIN_PULSE_S = 2;
  static constexpr float MAX_PULSE_S = 60;        // muss unter MAX_ON der Safety Circuit liegen
  static constexpr float MANUAL_PULSE_S = 60;
  static constexpr float MANUAL_GAP_S = 60;       // Mindestabstand und Freigabezeit im Handbetrieb
  static constexpr uint32_t HOUR_MS = 3600000UL;

  // Liefert die Pumpe, die jetzt laufen darf. Muss zyklisch aufgerufen werden.
  // Ist danach ledger_dirty() gesetzt, erst speichern, dann schalten.
  Pump tick(uint32_t now, const Inputs &in, const Settings &s) {
    if (!started_) {
      started_ = true;
      hour_start_ = release_since_ = sensors_since_ = last_end_ = now;  // Neustart zaehlt als Dosierung
    }
    while (now - hour_start_ >= HOUR_MS) {
      hour_start_ += HOUR_MS;
      ledger_.pos = (ledger_.pos + 1) % Ledger::SLOTS;
      ledger_.ml[0][ledger_.pos] = ledger_.ml[1][ledger_.pos] = 0;
      dirty_ = true;
    }

    const bool sensors_ok = in.ph >= 4.0f && in.ph <= 10.0f && in.orp >= 100.0f && in.orp <= 1000.0f;  // NAN -> false
    if (!in.release)
      release_since_ = now;
    if (!in.release || !sensors_ok)
      sensors_since_ = now;
    const Pump manual = manual_request_;
    manual_request_ = Pump::NONE;

    if (storage_fault_)
      return fault_(now, Status::STORAGE_FAULT, Alarm::STORAGE);
    if (!settings_ok_(s))
      return fault_(now, Status::CONFIG_FAULT, Alarm::CONFIG);

    if (active_ != Pump::NONE) {
      const bool allowed = in.release && (manual_active_ || (in.automatic && sensors_ok)) &&
                           (active_ == Pump::PH ? in.level_ph : in.level_cl);
      if (allowed && now - pulse_start_ < pulse_ms_)
        return active_;
      stop_(now);
    }

    if (!in.release) {
      alarm_ = Alarm::NONE;
      return none_(in.automatic ? Status::NO_RELEASE : Status::OFF);
    }

    if (manual != Pump::NONE && elapsed_(now, release_since_, MANUAL_GAP_S) && elapsed_(now, last_end_, MANUAL_GAP_S)) {
      const bool level = manual == Pump::PH ? in.level_ph : in.level_cl;
      if (level && start_(now, manual, MANUAL_PULSE_S, s, true))
        return active_;
    }

    alarm_ = Alarm::NONE;
    if (!in.automatic)
      return none_(Status::OFF);
    if (!sensors_ok) {
      alarm_ = Alarm::SENSOR;
      return none_(Status::SENSOR_FAULT);
    }
    if (!elapsed_(now, sensors_since_, s.settle_s))
      return none_(Status::SETTLING);

    // pH zuerst. Chlor nur, wenn kein pH-Impuls ansteht.
    Pump want = Pump::NONE;
    float pulse = 0;
    bool blocked = false;
    if (in.ph > s.ph_set + s.ph_deadband) {
      if (!in.level_ph) {
        alarm_ = Alarm::LEVEL_PH;
      } else if (remaining_s_(Pump::PH, s) < MIN_PULSE_S) {
        alarm_ = Alarm::LIMIT_PH;
      } else {
        want = Pump::PH;
        pulse = s.pulse_max_s * std::min(1.0f, (in.ph - s.ph_set) / s.ph_band);
      }
      blocked = want == Pump::NONE;
    }
    if (want == Pump::NONE && in.orp < s.orp_set - s.orp_deadband) {
      Alarm a = Alarm::NONE;
      if (in.ph > s.cl_ph_max) {
        a = Alarm::PH_TOO_HIGH;
      } else if (!in.level_cl) {
        a = Alarm::LEVEL_CL;
      } else if (remaining_s_(Pump::CL, s) < MIN_PULSE_S) {
        a = Alarm::LIMIT_CL;
      } else {
        want = Pump::CL;
        pulse = s.pulse_max_s * std::min(1.0f, (s.orp_set - in.orp) / s.orp_band);
      }
      if (want == Pump::NONE) {
        blocked = true;
        if (alarm_ == Alarm::NONE)
          alarm_ = a;
      }
    }
    if (want == Pump::NONE)
      return none_(blocked ? Status::BLOCKED : Status::IDLE);
    if (!elapsed_(now, last_end_, s.mix_pause_s))
      return none_(Status::MIXING);
    if (!start_(now, want, std::max(pulse, MIN_PULSE_S), s, false))
      return none_(Status::BLOCKED);
    return active_;
  }

  void request_manual(Pump p) { manual_request_ = p; }

  // Sofort stoppen, z. B. Taster, OTA oder Shutdown.
  void abort(uint32_t now) {
    manual_request_ = Pump::NONE;
    if (active_ != Pump::NONE)
      stop_(now);
  }

  // Ohne funktionierenden Speicher gibt es kein verlaessliches Tageslimit.
  void set_storage_fault() { storage_fault_ = true; }

  bool load(const Ledger &l) {
    if (!l.valid())
      return false;
    ledger_ = l;
    return true;
  }
  void reset_ledger() {
    ledger_ = Ledger{};
    dirty_ = true;
  }
  const Ledger &ledger() const { return ledger_; }
  bool ledger_dirty() const { return dirty_; }
  void ledger_saved() { dirty_ = false; }
  float dosed_24h(Pump p) const { return p == Pump::NONE ? 0 : ledger_.sum(index_(p)); }
  Status status() const { return status_; }
  Alarm alarm() const { return alarm_; }

  const char *status_text() const {
    switch (status_) {
      case Status::OFF: return "Automatik aus";
      case Status::NO_RELEASE: return "Keine Freigabe";
      case Status::SENSOR_FAULT: return "Messwert ungueltig";
      case Status::SETTLING: return "Einschwingzeit";
      case Status::MIXING: return "Mischpause";
      case Status::IDLE: return "Sollwerte erreicht";
      case Status::BLOCKED: return "Dosierung gesperrt";
      case Status::DOSING_PH: return "Dosiert pH-Senker";
      case Status::DOSING_CL: return "Dosiert Chlor";
      case Status::MANUAL_PH: return "Handbetrieb pH-Senker";
      case Status::MANUAL_CL: return "Handbetrieb Chlor";
      case Status::CONFIG_FAULT: return "Einstellungen ungueltig";
      case Status::STORAGE_FAULT: return "Speicherfehler";
    }
    return "?";
  }
  const char *alarm_text() const {
    switch (alarm_) {
      case Alarm::NONE: return "OK";
      case Alarm::SENSOR: return "Messwert fehlt oder unplausibel";
      case Alarm::LIMIT_PH: return "24-h-Limit pH-Senker erreicht";
      case Alarm::LIMIT_CL: return "24-h-Limit Chlor erreicht";
      case Alarm::LEVEL_PH: return "pH-Senker leer";
      case Alarm::LEVEL_CL: return "Chlor leer";
      case Alarm::PH_TOO_HIGH: return "pH zu hoch fuer Chlordosierung";
      case Alarm::CONFIG: return "Einstellungen ungueltig";
      case Alarm::STORAGE: return "Dosiermengen nicht speicherbar";
    }
    return "?";
  }

 private:
  static int index_(Pump p) { return p == Pump::PH ? 0 : 1; }
  static float rate_(Pump p, const Settings &s) { return p == Pump::PH ? s.rate_ph : s.rate_cl; }
  static bool elapsed_(uint32_t now, uint32_t since, float sec) { return (now - since) >= (uint32_t) (sec * 1000.0f); }
  static bool settings_ok_(const Settings &s) {
    for (float v : {s.ph_band, s.orp_band, s.rate_ph, s.rate_cl})
      if (!std::isfinite(v) || v <= 0)
        return false;
    for (float v : {s.ph_deadband, s.orp_deadband, s.limit_ph, s.limit_cl, s.mix_pause_s, s.settle_s})
      if (!std::isfinite(v) || v < 0)
        return false;
    return s.ph_set >= 6.5f && s.ph_set <= 8.0f && s.orp_set >= 400 && s.orp_set <= 850 && std::isfinite(s.cl_ph_max) &&
           s.pulse_max_s >= MIN_PULSE_S && s.pulse_max_s <= MAX_PULSE_S;
  }
  float remaining_s_(Pump p, const Settings &s) const {
    const float limit = p == Pump::PH ? s.limit_ph : s.limit_cl;
    return (limit - dosed_24h(p)) / rate_(p, s) * 60.0f;
  }
  bool start_(uint32_t now, Pump p, float sec, const Settings &s, bool manual) {
    sec = std::min(sec, remaining_s_(p, s));
    if (!(sec >= MIN_PULSE_S))
      return false;
    active_ = p;
    manual_active_ = manual;
    pulse_start_ = now;
    pulse_ms_ = (uint32_t) (sec * 1000.0f);
    pulse_rate_ = rate_(p, s);
    // Volle Menge vorab buchen: ein Absturz im Impuls darf das Limit nicht aushebeln.
    ledger_.ml[index_(p)][ledger_.pos] += pulse_rate_ * sec / 60.0f;
    dirty_ = true;
    if (p == Pump::PH) {
      status_ = manual ? Status::MANUAL_PH : Status::DOSING_PH;
    } else {
      status_ = manual ? Status::MANUAL_CL : Status::DOSING_CL;
    }
    return true;
  }
  void stop_(uint32_t now) {
    const uint32_t ran = now - pulse_start_;
    if (ran < pulse_ms_) {  // Abbruch: nicht dosierte Menge gutschreiben
      float &slot = ledger_.ml[index_(active_)][ledger_.pos];
      slot = std::max(0.0f, slot - pulse_rate_ * (pulse_ms_ - ran) / 60000.0f);
      dirty_ = true;
    }
    active_ = Pump::NONE;
    last_end_ = now;
  }
  Pump none_(Status st) {
    status_ = st;
    return Pump::NONE;
  }
  Pump fault_(uint32_t now, Status st, Alarm a) {
    if (active_ != Pump::NONE)
      stop_(now);
    alarm_ = a;
    return none_(st);
  }

  Ledger ledger_{};
  Pump active_{Pump::NONE};
  Pump manual_request_{Pump::NONE};
  Status status_{Status::OFF};
  Alarm alarm_{Alarm::NONE};
  bool started_{false}, manual_active_{false}, dirty_{false}, storage_fault_{false};
  uint32_t hour_start_{0}, release_since_{0}, sensors_since_{0}, last_end_{0};
  uint32_t pulse_start_{0}, pulse_ms_{0};
  float pulse_rate_{0};
};

}  // namespace efc
