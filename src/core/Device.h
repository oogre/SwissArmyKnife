#ifndef SAK_CORE_DEVICE_H
#define SAK_CORE_DEVICE_H

/*
  Device : classe de base de tous les composants au nouveau format.

  Un composant déclare dans son constructeur :
    - ses paramètres   : addParam("delay", readDelay)
        -> /<type>/<n>/delay [i]   règle la valeur et répond /<type>/<n>/delay/status
        -> /<type>/<n>/delay       (sans argument) renvoie seulement la valeur
        -> les paramètres sont sauvegardés automatiquement par /burn
    - ses commandes    : addCommand("run", "i", [this](const Message& m){ ... })
        -> /<type>/<n>/run [i]
        -> avec persist = true, les appels réussis sont rejoués par /burn
           (ex. /polyButton/N/add PIN : les broches survivent au redémarrage)
    - ses erreurs      : error("...") -> /error "<adresse du composant> : ..."
    - rien pour le debug : chaque composant a d'office le paramètre
        /<type>/<n>/debug 1|0, qui affiche sur le port série tout ce qu'il
        envoie avec send(). Il n'est pas sauvegardé par /burn.
    - un échec de création : fail("...") dans le constructeur
        (ex. broche incompatible). Le Router détruit alors le composant,
        renvoie /error, et ne consomme ni numéro ni ressource.

  Il n'écrit jamais d'adresse OSC à la main : path(), send(), reply()
  construisent "/<type>/<n>/..." pour lui.
*/

#include <Arduino.h>
#include <functional>
#include <vector>
#include "Message.h"

namespace sak {

  class Transport {
    public :
      virtual ~Transport() {}
      virtual void send(const Message& message) = 0;
      // Appelé en plus de send() pour les valeurs d'un composant en mode debug
      // (main.cpp l'affiche sur le port série).
      virtual void debug(const Message& message) {}
  };

  class Device {
    public :
      struct Param {
        String name;
        std::function<int32_t()>     get;
        std::function<void(int32_t)> set;
        bool burn = true;     // false : pas sauvegardé par /burn (ex. debug)
      };

      struct Command {
        String name;
        String signature;
        bool   persist;
        std::function<void(const Message&)> run;
      };

      // Un appel de commande persistante, mémorisé pour /burn.
      struct Call {
        String  name;
        Message message;
      };

      enum HandleResult { HANDLED, UNKNOWN, BAD_SIGNATURE };

      virtual ~Device() {}

      // Appelé une fois, après attach(), quand le composant connaît son adresse.
      virtual void begin() {}
      // Appelé à chaque loop().
      virtual void update() {}

      /* ---- identité, donnée par le Router ---- */
      void attach(const char* typeName, uint8_t index, Transport* transport, const Message& setup) {
        _typeName  = typeName;
        _index     = index;
        _transport = transport;
        _setup     = setup;
        // Ajouté ici plutôt que dans un constructeur : il arrive en dernier,
        // après les paramètres du composant, dans les listes d'adresses.
        addParam("debug", _debug);
        _params.back().burn = false;
      }
      const char*    typeName() const { return _typeName; }
      uint8_t        index() const    { return _index; }
      const Message& setupMessage() const { return _setup; }
      String         path() const     { return "/" + String(_typeName) + "/" + String((int)_index); }

      /* ---- appelé par le Router pour /<type>/<n>/<name> ---- */
      HandleResult handle(const String& name, const Message& message, String& expected) {
        for (size_t n = 0; n < _params.size(); n++) {
          Param& p = _params[n];
          if (p.name != name) continue;
          if (message.matches("i")) p.set(message.getInt(0));
          else if (!message.matches("")) { expected = "\"i\" or \"\""; return BAD_SIGNATURE; }
          reply(p.name, p.get());
          return HANDLED;
        }
        bool nameFound = false;
        for (size_t n = 0; n < _commands.size(); n++) {
          Command& c = _commands[n];
          if (c.name != name) continue;
          nameFound = true;
          // Plusieurs commandes peuvent partager un nom avec des signatures
          // différentes (ex. clear "" et clear "i").
          if (message.matches(c.signature)) {
            _errorRaised = false;
            c.run(message);
            // On ne rejoue au démarrage que les appels qui ont réussi.
            if (c.persist && !_errorRaised) {
              Call call; call.name = c.name; call.message = message;
              _history.push_back(call);
            }
            return HANDLED;
          }
          String quoted = "\"" + c.signature + "\"";
          expected = expected.length() ? expected + " or " + quoted : quoted;
        }
        return nameFound ? BAD_SIGNATURE : UNKNOWN;
      }

      bool setParam(const String& name, int32_t value) {
        for (size_t n = 0; n < _params.size(); n++) {
          if (_params[n].name == name) { _params[n].set(value); return true; }
        }
        return false;
      }

      // Les adresses OSC que ce composant écoute, avec leur signature :
      //   /potentiometer/0/delay "[i]"   (un paramètre : une valeur, ou rien pour la lire)
      //   /LCD/0/setCursor "ii"
      std::vector<String> addresses() const {
        std::vector<String> lines;
        for (size_t n = 0; n < _params.size(); n++) {
          lines.push_back(path() + "/" + _params[n].name + " \"[i]\"");
        }
        for (size_t n = 0; n < _commands.size(); n++) {
          lines.push_back(path() + "/" + _commands[n].name + " \"" + _commands[n].signature + "\"");
        }
        return lines;
      }

      const std::vector<Param>&   params() const   { return _params; }
      const std::vector<Command>& commands() const { return _commands; }
      const std::vector<Call>&    history() const  { return _history; }

      bool debugging() const    { return _debug; }
      void setDebug(bool on)    { _debug = on; }

      bool          failed() const  { return _failed; }
      const String& failure() const { return _failure; }

    protected :
      /* ---- outils pour les composants ---- */
      void addParam(const char* name, std::function<int32_t()> get, std::function<void(int32_t)> set) {
        Param p; p.name = name; p.get = get; p.set = set;
        _params.push_back(p);
      }
      void addParam(const char* name, uint32_t& ref) {
        uint32_t* ptr = &ref;
        addParam(name, [ptr]() { return (int32_t)*ptr; }, [ptr](int32_t v) { *ptr = v < 0 ? 0 : (uint32_t)v; });
      }
      void addParam(const char* name, int32_t& ref) {
        int32_t* ptr = &ref;
        addParam(name, [ptr]() { return *ptr; }, [ptr](int32_t v) { *ptr = v; });
      }
      void addParam(const char* name, bool& ref) {
        bool* ptr = &ref;
        addParam(name, [ptr]() { return (int32_t)(*ptr ? 1 : 0); }, [ptr](int32_t v) { *ptr = v == 1; });
      }

      void addCommand(const char* name, const char* signature, std::function<void(const Message&)> run, bool persist = false) {
        Command c; c.name = name; c.signature = signature; c.persist = persist; c.run = run;
        _commands.push_back(c);
      }

      // Les valeurs du composant (ex. /potentiometer/0 512).
      // En mode debug, elles sont aussi affichées sur le port série.
      void send(const Message& message) {
        if (!_transport) return;
        _transport->send(message);
        if (_debug) _transport->debug(message);
      }
      // /<type>/<n>/<name>/status value
      // (pas de debug : main.cpp affiche déjà toutes les réponses /status)
      void reply(const String& name, int32_t value) {
        if (_transport) _transport->send(Message(path() + "/" + name + "/status").addInt(value));
      }

      // À appeler dans le constructeur quand le composant ne peut pas
      // fonctionner. Ne pas envoyer de message ici : le composant n'a pas
      // encore d'adresse ; le Router s'en charge.
      void fail(const String& why) {
        _failed = true;
        _failure = why;
      }

      // /error "/<type>/<n> : what"
      // Appelé dans une commande persistante, empêche aussi qu'elle soit sauvegardée.
      void error(const String& what) {
        _errorRaised = true;
        if (_transport) _transport->send(Message("/error").addString(path() + " : " + what));
      }

    private :
      const char* _typeName = "";
      uint8_t     _index = 0;
      Transport*  _transport = nullptr;
      Message     _setup;
      std::vector<Param>   _params;
      std::vector<Command> _commands;
      std::vector<Call>    _history;
      bool                 _errorRaised = false;
      bool                 _failed = false;
      bool                 _debug = false;
      String               _failure;
  };
}

#endif /* SAK_CORE_DEVICE_H */
