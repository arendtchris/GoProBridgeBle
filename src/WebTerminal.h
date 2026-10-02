#pragma once

#include <Arduino.h>
#include <functional>

class Esp32CamBridge;
class MSP;
class AppSettings;
class License;

class WebTerminal {
public:
  using StartCallback = std::function<void()>;

  // Verknüpft Terminalbefehle mit Bridge, MSP, Einstellungen und Lizenzprüfung.
  void configure(Esp32CamBridge& bridge, MSP& msp, AppSettings& settings, License& license);
  // Startet den WLAN-Access-Point, Webserver und WebSocket-Endpunkt.
  bool begin();
  // Beendet WebSocket, Webserver und Access-Point.
  void stop();
  // Bereinigt WebSocket-Clients, solange der Server läuft.
  void update();
  // Prüft Lizenz und Befehl und leitet den Text an den passenden Handler weiter.
  void handleUserCommand(const String& cmd);

  // Meldet, ob Webserver und Access-Point aktiv sind.
  bool isRunning() const { return started; }
  // Liefert die SoftAP-Adresse oder eine leere Adresse, wenn der Server gestoppt ist.
  IPAddress localIP() const;

  // Gibt Text über Serial und bei aktivem Server auch per WebSocket aus.
  void print(const String& s);
  // Gibt Text mit Zeilenumbruch über beide Ausgabekanäle aus.
  void println(const String& s);
  // Formatiert Text und leitet ihn über print() weiter.
  void printf(const char* fmt, ...);

private:
  // Verarbeitet einen Lizenz-Aktivierungsbefehl oder eine Lizenz-JSON-Nachricht.
  void checkLicense(const String& cmd);
  // Bricht einen Befehl mit Ausgabe ab, wenn keine Kamera verbunden ist.
  bool requireConnected();

  // Gibt die verfügbaren Terminalbefehle und ihre Argumente aus.
  void cmdHelp();
  // Zeigt Gerätekennung und Lizenzstatus.
  void cmdDevice();
  // Löscht den lokal gespeicherten Lizenz-Hash.
  void cmdClearLicense();
  // Listet gespeicherte BLE-Bonds und bekannte Namen.
  void cmdBonds();
  // Löscht alle gespeicherten BLE-Bonds.
  void cmdClearBonds();
  // Gibt die Characteristic-Kanäle der verbundenen Kamera aus.
  void cmdChannels();
  // Trennt die Kamera und versucht eine automatische Neuverbindung.
  void cmdReconnect();
  // Verbindet sich mit allen Bonds oder mit dem angegebenen Bond-Index.
  void cmdBonded(const String& rest);
  // Sucht nach einer GoPro und verbindet sich mit dem gefundenen Gerät.
  void cmdScan();
  // Zeigt Verbindungs-, Verschlüsselungs-, Akku- und Aufnahmezustand.
  void cmdStatus();
  // Fragt Hardwareinformationen der verbundenen Kamera ab.
  void cmdHw();
  // Startet eine Aufnahme über den Kamera-Auslöser.
  void cmdRec();
  // Beendet eine Aufnahme über den Kamera-Auslöser.
  void cmdStop();
  // Zeigt, setzt oder löscht USER-Modus-Zuordnungen zu AUX-Bereichen.
  void cmdAux(const String& rest);
  // Fragt Auflösung und Bildrate ab und gibt ihre Labels aus.
  void cmdSettings();
  // Fragt einen Einstellungswert anhand seiner ID ab.
  void cmdGet(const String& rest);
  // Fragt unterstützte Werte einer Einstellung ab und listet sie auf.
  void cmdCapabilities(const String& rest);
  // Setzt einen Einstellungswert und fragt anschließend die Werte erneut ab.
  void cmdSet(const String& rest);
  // Gibt die vier aktuellen benutzerdefinierten OSD-Zeilen aus.
  void cmdOsd();
  // Zeigt, setzt oder löscht USER2-4-Zuordnungen zu Preset-Slots.
  void cmdUser(const String& rest);
  // Listet die aktuell im Kameraobjekt gespeicherten Presets.
  void cmdPresets();
  // Lädt ein Preset anhand des Listenindex.
  void cmdLoad(const String& rest);
  // Zeigt oder ändert den beim nächsten Start verwendeten FC-Link-Modus.
  void cmdFc(const String& rest);

  Esp32CamBridge* bridge_ = nullptr;
  MSP* msp_ = nullptr;
  AppSettings* settings_ = nullptr;
  License* license_ = nullptr;

  bool started = false;
  bool routesBound = false;
};

extern WebTerminal web;
