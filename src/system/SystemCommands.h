#ifndef SAK_SYSTEM_COMMANDS_H
#define SAK_SYSTEM_COMMANDS_H

/*
  Commandes système : réglages de la carte et gestion des sauvegardes.
  Mêmes adresses que l'ancien firmware, mais chaque valeur est vérifiée
  (/error sinon) et chaque réglage accepté est confirmé :

    -> /setup/SSID [NAME]                <- /setup/SSID/status NAME
    -> /setup/PWD [PASSWORD]             <- /setup/PWD/status 1     (jamais renvoyé en clair)
    -> /setup/hostname [NAME]            <- /setup/hostname/status NAME
    -> /setup/inPort [PORT]              <- /setup/inPort/status PORT
    -> /setup/outPort [PORT]             <- /setup/outPort/status PORT
    -> /setup/outIP [A, B, C, D]         <- /setup/outIP/status A B C D
    -> /setup/localIP [A, B, C, D]       (idem)
    -> /setup/gateway [A, B, C, D]       (idem)
    -> /setup/subnet [A, B, C, D]        (idem)
    -> /setup/conType [TYPE]             0 : point d'accès, 1 : WiFi existant, 2 : USB série
    Ces réglages s'appliquent au prochain démarrage (/restart).

    -> /setup/wait [MS]                  pause à chaque tour de loop(), immédiat
    -> /burn                             sauvegarde les composants -> /burn/status N
    -> /clear                            efface la sauvegarde et redémarre
    -> /reset                            efface TOUS les réglages et redémarre
    -> /restart                          redémarre

  Pas de dépendance à l'ESP32 ici : la mémoire (Settings) et le redémarrage
  sont fournis par main.cpp. Ça permet de tout tester sur ordinateur.
*/

#include "../core/Core.h"
#include "Settings.h"
#include <functional>

namespace sak {

  // Même valeur que (uint32_t)IPAddress(a, b, c, d) sur ESP32 : les adresses
  // déjà enregistrées par l'ancien firmware restent lues correctement.
  inline uint32_t packIP(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    return (uint32_t)a | ((uint32_t)b << 8) | ((uint32_t)c << 16) | ((uint32_t)d << 24);
  }

  inline bool validHostname(const String& name) {
    if (name.length() == 0 || name.length() > 32) return false;
    if (name.charAt(0) == '-' || name.charAt(name.length() - 1) == '-') return false;
    for (unsigned int n = 0; n < name.length(); n++) {
      char c = name.charAt(n);
      bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
      if (!ok) return false;
    }
    return true;
  }

  inline void installSystemCommands(Router& router, Settings& settings,
                                    std::function<void()> restart, uint32_t& wait) {
    Router* r = &router;
    Settings* s = &settings;

    // Réponse "<adresse>/status valeur"
    auto ok = [r](const char* address, const Message& value) {
      Message m(String(address) + "/status");
      m.args = value.args;
      r->send(m);
    };

    r->on("/setup/SSID", "s", "WiFi name (1 to 32 bytes), next startup", [r, s, ok](const Message& m) {
      String v = m.getString(0);
      if (v.length() == 0 || v.length() > 32) { r->error("/setup/SSID : 1 to 32 bytes, got " + String((int)v.length())); return; }
      s->putString("SSID", v);
      ok("/setup/SSID", m);
    });

    r->on("/setup/PWD", "s", "WiFi password : empty (open) or 8 to 63 characters, next startup", [r, s](const Message& m) {
      String v = m.getString(0);
      if (v.length() != 0 && (v.length() < 8 || v.length() > 63)) {
        r->error("/setup/PWD : empty or 8 to 63 characters, got " + String((int)v.length()));
        return;
      }
      s->putString("PWD", v);
      r->send(Message("/setup/PWD/status").addInt(1));
    });

    r->on("/setup/hostname", "s", "network name (letters, digits, -), next startup", [r, s, ok](const Message& m) {
      String v = m.getString(0);
      if (!validHostname(v)) { r->error("/setup/hostname : 1 to 32 letters, digits or - (not at the ends)"); return; }
      s->putString("hostname", v);
      ok("/setup/hostname", m);
    });

    const char* ports[] = { "inPort", "outPort" };
    for (int n = 0; n < 2; n++) {
      String key = ports[n];
      String address = "/setup/" + key;
      r->on(address, "i", "port 1 to 65535, next startup", [r, s, ok, key, address](const Message& m) {
        int32_t v = m.getInt(0);
        if (v < 1 || v > 65535) { r->error(address + " : 1 to 65535, got " + String((int)v)); return; }
        s->putUInt(key.c_str(), v);
        ok(address.c_str(), m);
      });
    }

    const char* addresses[] = { "outIP", "localIP", "gateway", "subnet" };
    for (int n = 0; n < 4; n++) {
      String key = addresses[n];
      String address = "/setup/" + key;
      r->on(address, "iiii", "IP address as 4 numbers 0 to 255, next startup", [r, s, ok, key, address](const Message& m) {
        for (size_t i = 0; i < 4; i++) {
          if (m.getInt(i) < 0 || m.getInt(i) > 255) { r->error(address + " : each number 0 to 255"); return; }
        }
        s->putUInt(key.c_str(), packIP(m.getInt(0), m.getInt(1), m.getInt(2), m.getInt(3)));
        ok(address.c_str(), m);
      });
    }

    r->on("/setup/conType", "i", "0 : access point, 1 : existing WiFi, 2 : USB serial, next startup", [r, s, ok](const Message& m) {
      int32_t v = m.getInt(0);
      if (v < 0 || v > 2) { r->error("/setup/conType : 0, 1 or 2, got " + String((int)v)); return; }
      s->putUChar("conType", v);
      ok("/setup/conType", m);
    });

    uint32_t* w = &wait;
    r->on("/setup/wait", "i", "pause in ms at each loop (0 to 1000), immediate", [r, s, ok, w](const Message& m) {
      int32_t v = m.getInt(0);
      if (v < 0 || v > 1000) { r->error("/setup/wait : 0 to 1000, got " + String((int)v)); return; }
      *w = v;
      s->putUInt("wait", v);
      ok("/setup/wait", m);
    });

    r->on("/setup/debug", "i", "1 : print every component's values on serial, 0 : stop, immediate", [r, ok](const Message& m) {
      int32_t v = m.getInt(0);
      if (v != 0 && v != 1) { r->error("/setup/debug : 0 or 1, got " + String((int)v)); return; }
      r->setDebug(v == 1);
      ok("/setup/debug", m);
    });

    r->on("/burn", "", "save the components, recreated at startup", [r, s](const Message&) {
      s->putString("burn", r->serialize());
      r->send(Message("/burn/status").addInt((int32_t)r->size()));
    });

    r->on("/clear", "", "erase the saved components and restart", [s, restart](const Message&) {
      s->remove("burn");
      restart();
    });

    r->on("/reset", "", "erase ALL settings (network, components) and restart", [s, restart](const Message&) {
      s->clear();
      restart();
    });

    r->on("/restart", "", "restart", [restart](const Message&) { restart(); });
  }
}

#endif /* SAK_SYSTEM_COMMANDS_H */
