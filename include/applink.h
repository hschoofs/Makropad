#pragma once

// Verbindung zur PC-App ueber USB-Seriell: eine JSON-Nachricht pro Zeile (Protokoll siehe PLAN.md).
// Zeilen, die nicht mit '{' beginnen, sind normale Protokollausgaben.
namespace applink {

// Vor Serial.begin() aufrufen (vergroessert den Empfangspuffer fuer Datei-Uploads)
void begin();
// Regelmaessig in loop() aufrufen: Nachrichten empfangen und beantworten
void update();
// true, solange die App Nachrichten schickt (Timeout config::APP_TIMEOUT_MS)
bool appConnected();
// true, wenn im seriellen Monitor 'i' getippt wurde (setzt sich zurueck)
bool takeInfoRequest();

}  // namespace applink
