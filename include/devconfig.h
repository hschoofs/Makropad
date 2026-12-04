#pragma once

// Konfigurationsdatei config::CONFIG_FILE (Makros + deaktivierte GIFs) auf dem FAT-Speicher
namespace devconfig {

// Laden und auf macros/gifs anwenden; fehlt die Datei oder ist sie defekt, bleiben die Standardwerte
void load();
// Aktuellen Stand speichern; false bei Fehler (z. B. USB-Laufwerk offen oder Speicher voll)
bool save();

}  // namespace devconfig
