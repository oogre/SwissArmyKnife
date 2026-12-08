#ifndef SAK_CORE_ROUTER_H
#define SAK_CORE_ROUTER_H

/*
  Router : reçoit tous les messages OSC et les distribue aux composants.

    /setup/<type> [args]        crée un composant   -> /<type>/<n>/status n
    /<type>/<n>/<param|cmd>     règle / commande un composant
    /<type>/last/<param|cmd>    idem, sur le dernier composant créé de ce type
    /describe                   liste les types disponibles
                                -> /describe/type <nom> <signature> <max> <ressource ou "">
                                -> /describe/resource <nom> <utilisé> <capacité>

  Les erreurs sont renvoyées en OSC : /error "message"
  (au lieu d'un throw qui redémarrait l'ESP).

  dispatch() renvoie false quand le message ne concerne pas un type
  enregistré : main.cpp le laisse alors aux handlers historiques.

  Persistance (/burn) : une ligne par composant, qui rejoue simplement
  son message de setup, ses paramètres, puis ses commandes persistantes :
    /setup/potentiometer i:34 delay=20 active=1 strob=0
    /setup/polyButton delay=100 active=1 strob=0 +add,i:4 +add,i:5
*/

#include <memory>
#include "Registry.h"

namespace sak {

  class Router {
    public :
      explicit Router(Transport& transport) : transport(transport) {}

      bool dispatch(const Message& message) {
        std::vector<String> parts = splitPath(message.address);
        if (parts.empty()) return false;

        if (parts.size() == 1 && parts[0] == "describe") {
          describe();
          return true;
        }

        if (parts.size() == 2 && parts[0] == "setup") {
          DeviceType* type = DeviceType::find(parts[1]);
          if (!type) return false;
          setup(type, message, true);
          return true;
        }

        if (parts.size() == 3) {
          DeviceType* type = DeviceType::find(parts[0]);
          if (!type) return false;
          Device* device = parts[1] == "last" ? last(type)
                         : isNumber(parts[1]) ? find(type, parts[1].toInt())
                         : nullptr;
          if (!device) {
            error(message.address + " : no " + type->name + " #" + parts[1] + " (send /setup/" + type->name + " first)");
            return true;
          }
          String expected = "";
          switch (device->handle(parts[2], message, expected)) {
            case Device::HANDLED : break;
            case Device::UNKNOWN :
              error(message.address + " : unknown command \"" + parts[2] + "\" for " + type->name);
              break;
            case Device::BAD_SIGNATURE :
              error(message.address + " : " + expected + " needed, \"" + message.signature() + "\" received");
              break;
          }
          return true;
        }
        return false;
      }

      void update() {
        for (size_t n = 0; n < devices.size(); n++) devices[n]->update();
      }

      size_t size() const { return devices.size(); }
      Device* at(size_t n) { return n < devices.size() ? devices[n].get() : nullptr; }

      Device* find(DeviceType* type, long index) {
        for (size_t n = 0; n < devices.size(); n++) {
          Device* d = devices[n].get();
          if (d->typeName() == type->name && d->index() == index) return d;
        }
        return nullptr;
      }

      Device* last(DeviceType* type) {
        for (size_t n = devices.size(); n > 0; n--) {
          Device* d = devices[n - 1].get();
          if (d->typeName() == type->name) return d;
        }
        return nullptr;
      }

      /* ---- persistance ---- */

      String serialize() const {
        String out = "";
        for (size_t n = 0; n < devices.size(); n++) {
          const Device* d = devices[n].get();
          const Message& s = d->setupMessage();
          String line = s.address;
          for (size_t a = 0; a < s.args.size(); a++) {
            line += " " + String(s.args[a].type) + ":" + escape(s.args[a].asString());
          }
          const std::vector<Device::Param>& params = d->params();
          for (size_t p = 0; p < params.size(); p++) {
            line += " " + params[p].name + "=" + String((long)params[p].get());
          }
          const std::vector<Device::Call>& history = d->history();
          for (size_t h = 0; h < history.size(); h++) {
            line += " +" + history[h].name;
            const Message& m = history[h].message;
            for (size_t a = 0; a < m.args.size(); a++) {
              line += "," + String(m.args[a].type) + ":" + escape(m.args[a].asString());
            }
          }
          out += line + "\n";
        }
        return out;
      }

      // Rejoue une ligne produite par serialize(). Renvoie false si elle est invalide.
      bool restore(const String& line) {
        std::vector<String> tokens = splitTokens(line);
        if (tokens.empty()) return false;
        Message setupMsg(tokens[0]);
        std::vector<String> parts = splitPath(tokens[0]);
        if (parts.size() != 2 || parts[0] != "setup") return false;
        DeviceType* type = DeviceType::find(parts[1]);
        if (!type) return false;

        for (size_t t = 1; t < tokens.size(); t++) {
          const String& tok = tokens[t];
          if (tok.charAt(0) != '+' && tok.length() >= 2 && tok.charAt(1) == ':') {
            String raw = unescape(tok.substring(2, tok.length()));
            switch (tok.charAt(0)) {
              case 'i': setupMsg.addInt(raw.toInt()); break;
              case 'f': setupMsg.addFloat(raw.toFloat()); break;
              case 's': setupMsg.addString(raw); break;
            }
          }
        }
        Device* device = setup(type, setupMsg, true);
        if (!device) return false;

        for (size_t t = 1; t < tokens.size(); t++) {
          const String& tok = tokens[t];
          if (tok.charAt(0) == '+') continue;
          int eq = tok.indexOf('=');
          if (eq > 0) device->setParam(tok.substring(0, eq), tok.substring(eq + 1, tok.length()).toInt());
        }

        // Commandes persistantes, dans l'ordre où elles avaient été appelées.
        for (size_t t = 1; t < tokens.size(); t++) {
          const String& tok = tokens[t];
          if (tok.charAt(0) != '+') continue;
          std::vector<String> fields = splitOn(tok.substring(1, tok.length()), ',');
          if (fields.empty()) continue;
          Message call(device->path() + "/" + fields[0]);
          for (size_t f = 1; f < fields.size(); f++) {
            const String& field = fields[f];
            if (field.length() < 2 || field.charAt(1) != ':') continue;
            String raw = unescape(field.substring(2, field.length()));
            switch (field.charAt(0)) {
              case 'i': call.addInt(raw.toInt()); break;
              case 'f': call.addFloat(raw.toFloat()); break;
              case 's': call.addString(raw); break;
            }
          }
          String expected = "";
          if (device->handle(fields[0], call, expected) != Device::HANDLED) {
            error(call.address + " : cannot replay saved command");
          }
        }
        return true;
      }

      void error(const String& what) {
        transport.send(Message("/error").addString(what));
      }

    private :
      Transport& transport;
      std::vector<std::unique_ptr<Device> > devices;

      Device* setup(DeviceType* type, const Message& message, bool sendStatus) {
        if (!message.matches(type->signature)) {
          error("/setup/" + String(type->name) + " : \"" + type->signature + "\" needed, \"" + message.signature() + "\" received");
          return nullptr;
        }
        if (type->count >= type->max) {
          error("/setup/" + String(type->name) + " : too many " + type->name + " (max " + String((int)type->max) + ")");
          return nullptr;
        }
        Resource* res = type->resource;
        if (res && res->full()) {
          error("/setup/" + String(type->name) + " : no " + res->name + " left ("
                + String((int)res->used) + "/" + String((int)res->capacity) + " used)");
          return nullptr;
        }
        Device* device = type->create(message);
        if (!device) {
          error("/setup/" + String(type->name) + " : creation failed");
          return nullptr;
        }
        if (device->failed()) {
          error("/setup/" + String(type->name) + " : " + device->failure());
          delete device;
          return nullptr;
        }
        if (res) res->used++;
        device->attach(type->name, type->count++, &transport, message);
        devices.push_back(std::unique_ptr<Device>(device));
        device->begin();
        if (sendStatus) {
          transport.send(Message(device->path() + "/status").addInt(device->index()));
        }
        return device;
      }

      void describe() {
        for (DeviceType* t = DeviceType::head(); t; t = t->next) {
          transport.send(Message("/describe/type")
                         .addString(t->name)
                         .addString(t->signature)
                         .addInt(t->max)
                         .addString(t->resource ? t->resource->name : ""));
        }
        // Chaque ressource une seule fois, même si plusieurs types la partagent.
        for (DeviceType* t = DeviceType::head(); t; t = t->next) {
          if (!t->resource) continue;
          bool seen = false;
          for (DeviceType* u = DeviceType::head(); u != t; u = u->next) {
            if (u->resource == t->resource) seen = true;
          }
          if (seen) continue;
          transport.send(Message("/describe/resource")
                         .addString(t->resource->name)
                         .addInt(t->resource->used)
                         .addInt(t->resource->capacity));
        }
      }

      static std::vector<String> splitTokens(const String& line) {
        std::vector<String> tokens;
        int start = 0, len = line.length();
        while (start < len) {
          while (start < len && (line.charAt(start) == ' ' || line.charAt(start) == '\r')) start++;
          if (start >= len) break;
          int end = line.indexOf(' ', start);
          if (end < 0) end = len;
          String tok = line.substring(start, end);
          tok.trim();
          if (tok.length()) tokens.push_back(tok);
          start = end;
        }
        return tokens;
      }

      static std::vector<String> splitOn(const String& s, char sep) {
        std::vector<String> out;
        int start = 0, len = s.length();
        while (start <= len) {
          int end = s.indexOf(sep, start);
          if (end < 0) end = len;
          out.push_back(s.substring(start, end));
          start = end + 1;
        }
        return out;
      }

      // Les espaces, virgules et retours à la ligne séparent les champs : on les encode.
      static String escape(const String& s) {
        String out = "";
        for (unsigned int n = 0; n < s.length(); n++) {
          char c = s.charAt(n);
          if (c == '%') out += "%25";
          else if (c == ' ') out += "%20";
          else if (c == ',') out += "%2C";
          else if (c == '\n') out += "%0A";
          else out += String(c);
        }
        return out;
      }
      static String unescape(const String& s) {
        String out = "";
        for (unsigned int n = 0; n < s.length(); n++) {
          char c = s.charAt(n);
          if (c == '%' && n + 2 < s.length()) {
            String code = s.substring(n + 1, n + 3);
            if (code == "25") { out += "%"; n += 2; continue; }
            if (code == "20") { out += " "; n += 2; continue; }
            if (code == "2C") { out += ","; n += 2; continue; }
            if (code == "0A") { out += "\n"; n += 2; continue; }
          }
          out += String(c);
        }
        return out;
      }
  };
}

#endif /* SAK_CORE_ROUTER_H */
