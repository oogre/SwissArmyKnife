#include <Arduino.h>
#include "Streaming.h"
#include <Preferences.h>
#include "Tools.h"
#include <EasyOsc.h>
#include "core/Core.h"

/*
  Nom de la carte : point d'accès WiFi (SSID) et nom réseau (hostname.local).
  scripts/upload.mjs génère src/DeviceName.h (ignoré par git) avec un nom
  unique pour chaque carte. Sans ce fichier, les valeurs par défaut s'appliquent.
  Ce ne sont que des valeurs par défaut : un SSID ou un hostname réglé par OSC
  et gardé en mémoire reste prioritaire.
*/
#if __has_include("DeviceName.h")
#include "DeviceName.h"
#endif
#ifndef DEVICE_NAME
#define DEVICE_NAME "SwissArmyKnife"
#endif
#ifndef DEVICE_HOSTNAME
#define DEVICE_HOSTNAME "knife"
#endif
#include "modules/Modules.h"   // tous les composants (voir docs/AJOUTER_UN_COMPOSANT.md)
#include "system/SystemCommands.h"

#define OUT Serial<<"<- "<<
#define IN Serial<<"-> "<<

Preferences prefs;
EasyOsc com;
uint32_t wait;

/*
  Seul point de contact entre le noyau (src/core) et EasyOsc.
  Le noyau ne connaît que sak::Message ; on convertit ici dans les deux sens.
*/
struct EasyOscTransport : sak::Transport {
  void send(const sak::Message& m) override {
    EasyOsc::MessageOSC out(m.address);
    for (size_t n = 0; n < m.args.size(); n++) {
      const sak::Value& v = m.args[n];
      switch (v.type) {
        case 'i': out.add((int32_t)v.i); break;
        case 'f': out.add((float)v.f);   break;
        case 's': out.add(v.s);          break;
      }
    }
    out.send(&com);
    // Les valeurs des capteurs ne sont affichées qu'en mode debug (voir debug()),
    // les réponses et les erreurs toujours.
    if (m.address.endsWith("/status") || m.address.startsWith("/error") || m.address.startsWith("/describe")) {
      OUT m.toString() + "\n";
    }
  }
  // Valeurs d'un composant en debug : /setup/debug 1 ou /<type>/<n>/debug 1
  void debug(const sak::Message& m) override {
    OUT m.toString() + "\n";
  }
};

sak::Message fromOsc(OSCMessage & msg) {
  char buffer[128];
  msg.getAddress(buffer);
  sak::Message m{String(buffer)};
  for (int n = 0; n < msg.size(); n++) {
    switch (msg.getType(n)) {
      case 'i': m.addInt(msg.getInt(n)); break;
      case 'f': m.addFloat(msg.getFloat(n)); break;
      case 's': msg.getString(n, buffer, sizeof(buffer)); m.addString(String(buffer)); break;
      case 'b': {                       // ex. image de l'OLED (1024 octets)
        std::vector<uint8_t> blob(msg.getBlobLength(n));
        if (blob.size()) msg.getBlob(n, blob.data(), blob.size());
        m.addBlob(blob.data(), blob.size());
        break;
      }
      default : m.addValue(sak::Value::Unsupported(msg.getType(n))); break;
    }
  }
  return m;
}

// La mémoire de l'ESP32 (NVS), vue par le noyau comme un sak::Settings.
struct PreferencesSettings : sak::Settings {
  Preferences& prefs;
  explicit PreferencesSettings(Preferences& p) : prefs(p) {}
  String   getString(const char* k, const String& d) override { return prefs.getString(k, d); }
  void     putString(const char* k, const String& v) override { prefs.putString(k, v); }
  uint32_t getUInt(const char* k, uint32_t d) override       { return prefs.getUInt(k, d); }
  void     putUInt(const char* k, uint32_t v) override       { prefs.putUInt(k, v); }
  uint8_t  getUChar(const char* k, uint8_t d) override       { return prefs.getUChar(k, d); }
  void     putUChar(const char* k, uint8_t v) override       { prefs.putUChar(k, v); }
  void     remove(const char* k) override                    { prefs.remove(k); }
  void     clear() override                                  { prefs.clear(); }
};

EasyOscTransport transport;
sak::Router router(transport);
PreferencesSettings settings(prefs);

void setup() {
  Serial.begin(115200);
  while(!Serial)delay(1);

  prefs.begin("SwissArmyKnife", false);

  OUT "To Reset Pref Timeout : short D4 to GND at startup \n";
  bool shoudResetPref = Tools::startingUp([]() {
    delay(50);
    Serial.print(".");
    pinMode(2, OUTPUT);
    digitalWrite(2, !digitalRead(2));
    pinMode(4, INPUT_PULLUP);
    return !digitalRead(4);
  }, 3000);
  if (shoudResetPref) {
    prefs.clear();
    OUT "ResetPref\n";
  }
  OUT "\nDONE\n";

  EasyOsc::ConnectionConf conf = EasyOsc::ConnectionConf()
                                 .setSSID(prefs.getString("SSID", DEVICE_NAME))
                                 .setPWD(prefs.getString("PWD", ""))
                                 .setHostname(prefs.getString("hostname", DEVICE_HOSTNAME))
                                 .setInPort(prefs.getUInt("inPort", 8888))
                                 .setOutPort(prefs.getUInt("outPort", 9999))
                                 .setOutIP(IPAddress(prefs.getUInt("outIP", (uint32_t)IPAddress(192, 168, 4, 255))))
                                 .setLocalIP(IPAddress(prefs.getUInt("localIP", (uint32_t)IPAddress(192, 168, 4, 1))))
                                 .setGateway(IPAddress(prefs.getUInt("gateway", (uint32_t)IPAddress(192, 168, 4, 1))))
                                 .setSubnet(IPAddress(prefs.getUInt("subnet", (uint32_t)IPAddress(255, 255, 0, 0))))
                                 .setConType((EasyOsc::CONNECTION_TYPE)prefs.getUChar("conType", (uint8_t)EasyOsc::CONNECTION_TYPE::ACCESS_POINT));

  wait = prefs.getUInt("wait", 0);

  com = EasyOsc(conf);
  Serial.println(com.toString());
  com.begin([](){
    Serial.print(".");
    pinMode(2, OUTPUT);
    digitalWrite(2, !digitalRead(2));
    return true;
  }, [](){
    pinMode(2, OUTPUT);
    digitalWrite(2, 0);
    return true;
  });
  
  /* Tous les messages OSC passent par le Router : commandes système
     (system/SystemCommands.h) puis composants (modules/).
     La LED de la carte clignote à chaque message reçu. */
  IN com.onMessage("*", {
    [](OSCMessage & msg) {
      pinMode(2, OUTPUT);
      digitalWrite(2, !digitalRead(2));
      sak::Message m = fromOsc(msg);
      if (!router.dispatch(m)) {
        router.error(m.address + " : unknown address (send /describe for the list)");
      }
    }
  });

  sak::installSystemCommands(router, settings, []() { ESP.restart(); }, wait);

  // Chaque composant créé (par /setup ou par /burn) affiche les adresses qu'il écoute.
  router.onAddresses([](const String& line) { IN line + "\n"; });

  { // composants sauvegardés par /burn
    String burned = prefs.getString("burn", "");
    if (burned != "") {
      Serial.println("***************** BURNED ******************");
      Serial.println(burned);
      int lines = Tools::countChar(burned, '\n');
      for (int i = 0; i < lines; i++) {
        String line = Tools::getString(burned, '\n', i);
        // Les sauvegardes de l'ancien firmware (lignes qui commencent par un
        // numéro de type) sont ignorées : refaire le setup puis /burn.
        if (line.startsWith("/")) router.restore(line);
      }
    }
  }

  Serial.println("\n***************** OSC ******************");
  Serial.println("\nSYSTEM SETUP");
  for (const String& line : router.helpSystem()) { IN line + "\n"; }
  Serial.println("\nMODULES SETUP");
  for (const String& line : router.helpModules()) { IN line + "\n"; }
  for (const String& problem : router.conflicts()) { OUT "/error " + problem + "\n"; }
}

void loop() {
  com.update();
  router.update();

  if(wait>0){
    delay(wait);
  }
}
