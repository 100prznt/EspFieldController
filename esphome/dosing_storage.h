// Verbindet die Dosierlogik mit dem Flash-Speicher von ESPHome.
#pragma once
#include "dosing_controller.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"

namespace efc {

// Nicht als ESPHome-"globals": deren Speicher wird vor den eigenen Includes angelegt.
inline DosingController &dosing() {
  static DosingController controller;
  return controller;
}

inline esphome::ESPPreferenceObject &ledger_pref() {
  static auto pref = esphome::global_preferences->make_preference<Ledger>(0xEFC0D05E, true);
  return pref;
}

inline void load_ledger(DosingController &c) {
  Ledger l;
  if (!ledger_pref().load(&l) || !c.load(l))
    ESP_LOGW("dosing", "Keine gespeicherten Dosiermengen, Zaehler startet bei 0");
}

// Sofort ins Flash schreiben, nicht erst zum naechsten flash_write_interval.
inline bool save_ledger(DosingController &c) {
  if (!c.ledger_dirty())
    return true;
  if (!ledger_pref().save(&c.ledger()) || !esphome::global_preferences->sync()) {
    ESP_LOGE("dosing", "Dosiermengen konnten nicht gespeichert werden, Dosierung gesperrt");
    return false;
  }
  c.ledger_saved();
  return true;
}

}  // namespace efc
